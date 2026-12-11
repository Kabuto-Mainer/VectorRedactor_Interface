#include "export/SvgShapes.hpp"

#include "Interfaces/IRenderer.hpp"
#include "Utils/Matrix3F.hpp"
#include "Utils/Vec2F.hpp"
#include "export/BezierShape.hpp"
#include "export/Components.hpp"
#include "export/EllipseShape.hpp"
#include "export/ImageShape.hpp"
#include "export/LineShape.hpp"
#include "export/PenStrokeShape.hpp"
#include "export/Polygon.hpp"
#include "export/RectangleShape.hpp"
#include "export/TextShape.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <iterator>
#include <limits>
#include <list>
#include <memory>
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

/* ====================== XML ====================== */

struct SvgElement
{
    std::string                                  name;
    std::unordered_map<std::string, std::string> attributes;
    std::string                                  text;
}; // struct SvgElement

bool isSpace(char symbol)
{
    return std::isspace(static_cast<unsigned char>(symbol)) != 0;
}

bool startsWith(const std::string& text, std::size_t position, std::string_view prefix)
{
    return text.compare(position, prefix.size(), prefix) == 0;
}

void skipWhitespace(const std::string& text, std::size_t& position)
{
    while (position < text.size() && isSpace(text[position]))
    {
        ++position;
    }
}

bool skipMisc(const std::string& text, std::size_t& position)
{
    while (position < text.size())
    {
        skipWhitespace(text, position);

        if (startsWith(text, position, "<!--"))
        {
            const std::size_t end = text.find("-->", position + 4);
            if (end == std::string::npos)
            {
                return false;
            }
            position = end + 3;
            continue;
        }

        if (startsWith(text, position, "<?"))
        {
            const std::size_t end = text.find("?>", position + 2);
            if (end == std::string::npos)
            {
                return false;
            }
            position = end + 2;
            continue;
        }

        if (startsWith(text, position, "<!"))
        {
            const std::size_t end = text.find('>', position + 2);
            if (end == std::string::npos)
            {
                return false;
            }
            position = end + 1;
            continue;
        }

        break;
    }

    return true;
}

std::string unescapeXml(std::string_view text)
{
    std::string result;
    result.reserve(text.size());

    for (std::size_t i = 0; i < text.size(); ++i)
    {
        if (text[i] != '&')
        {
            result += text[i];
            continue;
        }

        if (text.substr(i, 5) == "&amp;")
        {
            result += '&';
            i += 4;
        }
        else if (text.substr(i, 4) == "&lt;")
        {
            result += '<';
            i += 3;
        }
        else if (text.substr(i, 4) == "&gt;")
        {
            result += '>';
            i += 3;
        }
        else if (text.substr(i, 6) == "&quot;")
        {
            result += '"';
            i += 5;
        }
        else if (text.substr(i, 6) == "&apos;")
        {
            result += '\'';
            i += 5;
        }
        else
        {
            result += text[i];
        }
    }

    return result;
}

std::string escapeXml(std::string_view text)
{
    std::string result;
    result.reserve(text.size());

    for (const char symbol : text)
    {
        switch (symbol)
        {
            case '&':
                result += "&amp;";
                break;
            case '<':
                result += "&lt;";
                break;
            case '>':
                result += "&gt;";
                break;
            case '"':
                result += "&quot;";
                break;
            default:
                result += symbol;
                break;
        }
    }

    return result;
}

bool parseElement(const std::string& content, std::size_t& position, SvgElement& element)
{
    if (!skipMisc(content, position) || position >= content.size() || content[position] != '<')
    {
        return false;
    }

    if (position + 1 >= content.size() || content[position + 1] == '/')
    {
        return false;
    }

    ++position;
    const std::size_t name_start = position;
    while (
        position < content.size() && !isSpace(content[position]) && content[position] != '>' && content[position] != '/'
    )
    {
        ++position;
    }

    if (position == name_start)
    {
        return false;
    }

    element.name = content.substr(name_start, position - name_start);

    while (true)
    {
        skipWhitespace(content, position);

        if (position >= content.size())
        {
            return false;
        }

        if (content[position] == '/')
        {
            if (position + 1 >= content.size() || content[position + 1] != '>')
            {
                return false;
            }
            position += 2;
            return true;
        }

        if (content[position] == '>')
        {
            ++position;
            break;
        }

        const std::size_t attribute_start = position;
        while (position < content.size() &&
               !isSpace(content[position]) &&
               content[position] != '=' &&
               content[position] != '>' &&
               content[position] != '/')
        {
            ++position;
        }

        if (position == attribute_start)
        {
            return false;
        }

        const std::string attribute_name = content.substr(attribute_start, position - attribute_start);
        skipWhitespace(content, position);

        std::string attribute_value;
        if (position < content.size() && content[position] == '=')
        {
            ++position;
            skipWhitespace(content, position);

            if (position >= content.size())
            {
                return false;
            }

            if (content[position] == '"' || content[position] == '\'')
            {
                const char        quote       = content[position++];
                const std::size_t value_start = position;
                while (position < content.size() && content[position] != quote)
                {
                    ++position;
                }
                if (position >= content.size())
                {
                    return false;
                }
                attribute_value = unescapeXml(std::string_view(content).substr(value_start, position - value_start));
                ++position;
            }
            else
            {
                const std::size_t value_start = position;
                while (position < content.size() &&
                       !isSpace(content[position]) &&
                       content[position] != '>' &&
                       content[position] != '/')
                {
                    ++position;
                }
                attribute_value = unescapeXml(std::string_view(content).substr(value_start, position - value_start));
            }
        }

        element.attributes[attribute_name] = std::move(attribute_value);
    }

    const std::string close_tag   = "</" + element.name;
    const std::size_t close_start = content.find(close_tag, position);
    if (close_start == std::string::npos)
    {
        return false;
    }

    std::size_t close_end = close_start + close_tag.size();
    skipWhitespace(content, close_end);
    if (close_end >= content.size() || content[close_end] != '>')
    {
        return false;
    }

    if (element.name == "text")
    {
        element.text = unescapeXml(std::string_view(content).substr(position, close_start - position));
    }

    position = close_end + 1;
    return true;
}

void restoreStream(std::istream& stream, std::streampos position)
{
    if (position == std::streampos(-1))
    {
        return;
    }

    stream.clear();
    stream.seekg(position);
}

bool readElement(std::istream& stream, SvgElement& element)
{
    const std::streampos start = stream.tellg();

    const std::string content((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    std::size_t       position = 0;

    if (!parseElement(content, position, element))
    {
        restoreStream(stream, start);
        return false;
    }

    if (start != std::streampos(-1))
    {
        stream.clear();
        stream.seekg(start + static_cast<std::streamoff>(position));
        if (!stream)
        {
            restoreStream(stream, start);
            return false;
        }
    }

    return true;
}

/* ====================== attributes ====================== */

const std::string* findAttribute(const SvgElement& element, const char* name)
{
    const auto found = element.attributes.find(name);
    return found == element.attributes.end() ? nullptr : &found->second;
}

bool parseUInt64(std::string_view text, std::uint64_t& value)
{
    const std::string copy(text);
    char*             end    = nullptr;
    const auto        parsed = std::strtoull(copy.c_str(), &end, 10);

    if (end == copy.c_str() || *end != '\0')
    {
        return false;
    }

    value = static_cast<std::uint64_t>(parsed);
    return true;
}

bool parseFloatText(std::string_view text, float& value)
{
    const std::string copy(text);
    char*             end    = nullptr;
    const float       parsed = std::strtof(copy.c_str(), &end);

    if (end == copy.c_str() || !std::isfinite(parsed))
    {
        return false;
    }

    value = parsed;
    return true;
}

float floatAttribute(const SvgElement& element, const char* name, float fallback)
{
    const std::string* text = findAttribute(element, name);
    float              value{};

    if (text == nullptr || !parseFloatText(*text, value))
    {
        return fallback;
    }

    return value;
}

int intAttribute(const SvgElement& element, const char* name, int fallback)
{
    const std::string* text = findAttribute(element, name);
    if (text == nullptr)
    {
        return fallback;
    }

    const std::string copy(*text);
    char*             end   = nullptr;
    const long        value = std::strtol(copy.c_str(), &end, 10);

    if (end == copy.c_str())
    {
        return fallback;
    }

    const long minimum = static_cast<long>(std::numeric_limits<int>::min());
    const long maximum = static_cast<long>(std::numeric_limits<int>::max());
    return static_cast<int>(std::clamp(value, minimum, maximum));
}

bool matchesType(const SvgElement& element, IDocument::TShape::TypeID type_id, std::string_view tag)
{
    if (const std::string* type = findAttribute(element, "data-kabuto-type"))
    {
        std::uint64_t parsed = 0;
        return parseUInt64(*type, parsed) && parsed == type_id;
    }

    return element.name == tag;
}

/* ====================== color ====================== */

std::string colorToHex(const IRenderer::Color& color)
{
    char buffer[8];
    std::snprintf(buffer, sizeof(buffer), "#%02X%02X%02X", color.r, color.g, color.b);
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

std::optional<IRenderer::Color> parseHexColor(std::string_view text)
{
    if (text.empty() || text.front() != '#')
    {
        return std::nullopt;
    }

    const std::string_view digits      = text.substr(1);
    std::uint8_t           channels[4] = {0U, 0U, 0U, 255U};

    if (digits.size() == 3 || digits.size() == 4)
    {
        for (std::size_t i = 0; i < digits.size(); ++i)
        {
            const int digit = hexDigit(digits[i]);
            if (digit < 0)
            {
                return std::nullopt;
            }
            channels[i] = static_cast<std::uint8_t>(digit * 17);
        }

        return IRenderer::Color{channels[0], channels[1], channels[2], channels[3]};
    }

    if (digits.size() != 6 && digits.size() != 8)
    {
        return std::nullopt;
    }

    for (std::size_t i = 0; i < digits.size() / 2; ++i)
    {
        const int high = hexDigit(digits[2 * i]);
        const int low  = hexDigit(digits[2 * i + 1]);

        if (high < 0 || low < 0)
        {
            return std::nullopt;
        }

        channels[i] = static_cast<std::uint8_t>(high * 16 + low);
    }

    return IRenderer::Color{channels[0], channels[1], channels[2], channels[3]};
}

IRenderer::Color parseColor(const SvgElement& element)
{
    IRenderer::Color color{0U, 0U, 0U, 255U};

    const std::string* fill         = findAttribute(element, "fill");
    const std::string* stroke       = findAttribute(element, "stroke");
    const std::string* source       = nullptr;
    const char*        opacity_name = "fill-opacity";

    if (fill != nullptr && *fill != "none")
    {
        source = fill;
    }
    else if (stroke != nullptr && *stroke != "none")
    {
        source       = stroke;
        opacity_name = "stroke-opacity";
    }

    if (source != nullptr)
    {
        if (const auto parsed = parseHexColor(*source))
        {
            color = *parsed;
        }
    }

    const float opacity = std::clamp(floatAttribute(element, opacity_name, 1.0F), 0.0F, 1.0F);
    color.a = static_cast<std::uint8_t>(std::clamp(static_cast<int>(std::lround(static_cast<float>(color.a) * opacity)),
                                                   0, 255));

    return color;
}

void writeColorAttribute(std::ostream& stream, const char* name, const IRenderer::Color& color)
{
    stream << ' ' << name << "=\"" << colorToHex(color) << '"';

    if (color.a != 255)
    {
        stream << ' ' << name << "-opacity=\"" << (static_cast<float>(color.a) / 255.0F) << '"';
    }
}

/* ====================== transform ====================== */

constexpr float PI = 3.14159265358979323846F;

std::string transformToString(const Vec2F& scaling, float rotation, const Vec2F& translation)
{
    std::ostringstream stream;
    stream << std::setprecision(std::numeric_limits<float>::max_digits10) << "translate(" << translation.x() << ' '
           << translation.y() << ") rotate(" << (rotation * 180.0F / PI) << ") scale(" << scaling.x() << ' '
           << scaling.y() << ')';
    return stream.str();
}

bool readNumber(const std::string& text, std::size_t& position, float& value)
{
    while (position < text.size() && (isSpace(text[position]) || text[position] == ','))
    {
        ++position;
    }

    if (position >= text.size())
    {
        return false;
    }

    char*       end    = nullptr;
    const float parsed = std::strtof(text.c_str() + position, &end);
    if (end == text.c_str() + position || !std::isfinite(parsed))
    {
        return false;
    }

    value    = parsed;
    position = static_cast<std::size_t>(end - text.c_str());
    return true;
}

bool parseTransformAttribute(const SvgElement& element, Matrix3F& result)
{
    result = Matrix3F::identity();

    const std::string* attribute = findAttribute(element, "transform");
    if (attribute == nullptr)
    {
        return true;
    }

    const std::string text     = *attribute;
    std::size_t       position = 0;

    while (true)
    {
        while (position < text.size() && (isSpace(text[position]) || text[position] == ','))
        {
            ++position;
        }

        if (position >= text.size())
        {
            return true;
        }

        const std::size_t name_start = position;
        while (position < text.size() && std::isalpha(static_cast<unsigned char>(text[position])))
        {
            ++position;
        }

        if (position == name_start)
        {
            return false;
        }

        const std::string name = text.substr(name_start, position - name_start);
        while (position < text.size() && isSpace(text[position]))
        {
            ++position;
        }

        if (position >= text.size() || text[position] != '(')
        {
            return false;
        }
        ++position;

        std::vector<float> arguments;
        while (true)
        {
            while (position < text.size() && (isSpace(text[position]) || text[position] == ','))
            {
                ++position;
            }

            if (position >= text.size())
            {
                return false;
            }

            if (text[position] == ')')
            {
                ++position;
                break;
            }

            float value{};
            if (!readNumber(text, position, value))
            {
                return false;
            }
            arguments.push_back(value);
        }

        Matrix3F operation = Matrix3F::identity();

        if (name == "translate" && (arguments.size() == 1 || arguments.size() == 2))
        {
            operation = Matrix3F::translation(arguments[0], arguments.size() == 2 ? arguments[1] : 0.0F);
        }
        else if (name == "scale" && (arguments.size() == 1 || arguments.size() == 2))
        {
            operation = Matrix3F::scaling(arguments[0], arguments.size() == 2 ? arguments[1] : arguments[0]);
        }
        else if (name == "rotate" && (arguments.size() == 1 || arguments.size() == 3))
        {
            const Matrix3F rotation = Matrix3F::rotation(arguments[0] * PI / 180.0F);

            if (arguments.size() == 3)
            {
                operation = Matrix3F::translation(arguments[1], arguments[2]) *
                            rotation *
                            Matrix3F::translation(-arguments[1], -arguments[2]);
            }
            else
            {
                operation = rotation;
            }
        }
        else if (name == "matrix" && arguments.size() == 6)
        {
            operation = Matrix3F(Matrix3F::Storage{
                {
                 {arguments[0], arguments[2], arguments[4]},
                 {arguments[1], arguments[3], arguments[5]},
                 {0.0F, 0.0F, 1.0F},
                 }
            });
        }
        else
        {
            return false;
        }

        result = result * operation;
    }
}

void writeTransformAttribute(std::ostream& stream, const Vec2F& scaling, float rotation, const Vec2F& translation)
{
    stream << " transform=\"" << transformToString(scaling, rotation, translation) << '"';
}

/* ====================== points / path ====================== */

void writePoints(std::ostream& stream, const std::list<Vec2F>& points)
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

bool parsePoints(const std::string& text, std::list<Vec2F>& points)
{
    std::size_t position = 0;

    while (true)
    {
        while (position < text.size() && (isSpace(text[position]) || text[position] == ','))
        {
            ++position;
        }

        if (position >= text.size())
        {
            break;
        }

        float x{};
        if (!readNumber(text, position, x))
        {
            return false;
        }

        while (position < text.size() && (isSpace(text[position]) || text[position] == ','))
        {
            ++position;
        }

        float y{};
        if (!readNumber(text, position, y))
        {
            return false;
        }

        points.emplace_back(x, y);
    }

    return !points.empty();
}

bool parsePath(const std::string& text, std::vector<Shapes::BezierNode>& nodes, bool& closed)
{
    nodes.clear();
    closed = false;

    std::size_t position = 0;
    char        command  = '\0';
    Vec2F       current{};

    const auto closeDuplicate = [&nodes, &closed]()
    {
        if (nodes.size() < 2)
        {
            closed = true;
            return;
        }

        const Vec2F first_anchor = nodes.front().anchor;
        const Vec2F last_anchor  = nodes.back().anchor;
        closed                   = true;

        if ((first_anchor - last_anchor).len2() <= 1e-8F)
        {
            nodes.front().handle_in = nodes.back().handle_in;
            nodes.pop_back();
        }
    };

    while (true)
    {
        while (position < text.size() && (isSpace(text[position]) || text[position] == ','))
        {
            ++position;
        }

        if (position >= text.size())
        {
            break;
        }

        if (std::isalpha(static_cast<unsigned char>(text[position])))
        {
            command = text[position++];
        }

        if (command == 'Z' || command == 'z')
        {
            closeDuplicate();
            break;
        }

        if (command == '\0')
        {
            return false;
        }

        const bool  relative = std::islower(static_cast<unsigned char>(command)) != 0;
        const char  upper    = static_cast<char>(std::toupper(static_cast<unsigned char>(command)));
        const Vec2F base     = relative ? current : Vec2F{};

        if (upper == 'M' || upper == 'L')
        {
            float x{};
            float y{};
            if (!readNumber(text, position, x) || !readNumber(text, position, y))
            {
                return false;
            }

            const Vec2F point = base + Vec2F{x, y};

            if (upper == 'M' && nodes.empty())
            {
                nodes.push_back(Shapes::BezierNode{point, point, point});
            }
            else
            {
                nodes.push_back(Shapes::BezierNode{point, point, point});
            }

            current = point;

            if (upper == 'M')
            {
                command = relative ? 'l' : 'L';
            }
        }
        else if (upper == 'C')
        {
            float c1x{};
            float c1y{};
            float c2x{};
            float c2y{};
            float x{};
            float y{};

            if (!readNumber(text, position, c1x) ||
                !readNumber(text, position, c1y) ||
                !readNumber(text, position, c2x) ||
                !readNumber(text, position, c2y) ||
                !readNumber(text, position, x) ||
                !readNumber(text, position, y))
            {
                return false;
            }

            if (nodes.empty())
            {
                nodes.push_back(Shapes::BezierNode{current, current, current});
            }

            const Vec2F control_1 = base + Vec2F{c1x, c1y};
            const Vec2F control_2 = base + Vec2F{c2x, c2y};
            const Vec2F anchor    = base + Vec2F{x, y};

            nodes.back().handle_out = control_1;
            nodes.push_back(Shapes::BezierNode{anchor, control_2, anchor});
            current = anchor;
        }
        else
        {
            return false;
        }
    }

    return true;
}

/* ====================== shape helpers ====================== */

std::uint64_t typeId(IDocument::TShape::TypeID value)
{
    return value;
}

void writeTypeAttribute(std::ostream& stream, IDocument::TShape::TypeID type_id)
{
    stream << " data-kabuto-type=\"" << typeId(type_id) << '"';
}

void applyColor(const SvgElement& element, IDocument::TShape& shape)
{
    IDocument::AShapeComponent* component = nullptr;
    if (shape.queryComponent(Document::ColorComponent::COID, &component) == IDocument::TShape::Error::SUCCESS &&
        component != nullptr)
    {
        static_cast<Document::ColorComponent*>(component)->setColor(parseColor(element));
    }
}

bool applyTransform(const SvgElement& element, IDocument::TShape& shape)
{
    Matrix3F transform;
    if (!parseTransformAttribute(element, transform))
    {
        return false;
    }

    shape.setTransform(transform * shape.transform());
    return true;
}

template<typename Function>
std::optional<std::unique_ptr<IDocument::TShape>> runLoad(std::istream& stream, Function&& function)
{
    const std::streampos start = stream.tellg();

    SvgElement element;
    if (!readElement(stream, element))
    {
        return std::nullopt;
    }

    std::unique_ptr<IDocument::TShape> shape;
    if (!function(element, shape) || !shape)
    {
        restoreStream(stream, start);
        return std::nullopt;
    }

    return shape;
}

/* ====================== rectangle ====================== */

void writeRectangle(std::ostream& stream, const Shapes::RectangleShape& shape)
{
    stream << "<rect x=\"-0.5\" y=\"-0.5\" width=\"1\" height=\"1\"";
    writeColorAttribute(stream, "fill", shape.color());
    writeTransformAttribute(stream, shape.scaling(), shape.rotation(), shape.translation());
    writeTypeAttribute(stream, shape.tid());
    stream << "/>\n";
}

/* ====================== ellipse ====================== */

void writeEllipse(std::ostream& stream, const Shapes::EllipseShape& shape)
{
    stream << "<ellipse cx=\"0\" cy=\"0\" rx=\"0.5\" ry=\"0.5\"";
    writeColorAttribute(stream, "fill", shape.color());
    writeTransformAttribute(stream, shape.scaling(), shape.rotation(), shape.translation());
    writeTypeAttribute(stream, shape.tid());
    stream << "/>\n";
}

/* ====================== polygon ====================== */

void writePolygon(std::ostream& stream, const Shapes::PolygonShape& shape)
{
    stream << "<polygon points=\"";
    writePoints(stream, shape.points());
    stream << '"';
    writeColorAttribute(stream, "fill", shape.color());
    writeTransformAttribute(stream, shape.scaling(), shape.rotation(), shape.translation());
    writeTypeAttribute(stream, shape.tid());
    stream << "/>\n";
}

/* ====================== line ====================== */

void writeLine(std::ostream& stream, const Shapes::LineShape& shape)
{
    const std::list<Vec2F>& points = shape.points();

    if (points.size() == 2)
    {
        auto first  = points.begin();
        auto second = std::next(first);

        stream << "<line x1=\"" << first->x() << "\" y1=\"" << first->y() << "\" x2=\"" << second->x() << "\" y2=\""
               << second->y() << '"';
        writeColorAttribute(stream, "stroke", shape.color());
        writeTransformAttribute(stream, shape.scaling(), shape.rotation(), shape.translation());
        writeTypeAttribute(stream, shape.tid());
        stream << "/>\n";
        return;
    }

    stream << "<polyline points=\"";
    writePoints(stream, points);
    stream << "\" fill=\"none\"";
    writeColorAttribute(stream, "stroke", shape.color());
    writeTransformAttribute(stream, shape.scaling(), shape.rotation(), shape.translation());
    writeTypeAttribute(stream, shape.tid());
    stream << "/>\n";
}

/* ====================== bezier ====================== */

std::string bezierPath(const Shapes::BezierShape& shape)
{
    const std::vector<Shapes::BezierNode>& nodes = shape.nodes();
    if (nodes.empty())
    {
        return {};
    }

    std::ostringstream stream;
    stream << std::setprecision(std::numeric_limits<float>::max_digits10) << 'M' << ' ' << nodes.front().anchor.x()
           << ' ' << nodes.front().anchor.y();

    const std::size_t segment_count = shape.closed() ? nodes.size() : nodes.size() - 1;
    for (std::size_t i = 0; i < segment_count; ++i)
    {
        const Shapes::BezierNode& first  = nodes[i];
        const Shapes::BezierNode& second = nodes[(i + 1) % nodes.size()];

        stream << " C " << first.handle_out.x() << ' ' << first.handle_out.y() << ' ' << second.handle_in.x() << ' '
               << second.handle_in.y() << ' ' << second.anchor.x() << ' ' << second.anchor.y();
    }

    if (shape.closed())
    {
        stream << " Z";
    }

    return stream.str();
}

void writeBezier(std::ostream& stream, const Shapes::BezierShape& shape)
{
    stream << "<path d=\"" << bezierPath(shape) << "\" fill=\"none\"";
    writeColorAttribute(stream, "stroke", shape.color());
    writeTransformAttribute(stream, shape.scaling(), shape.rotation(), shape.translation());
    writeTypeAttribute(stream, shape.tid());
    stream << "/>\n";
}

/* ====================== pen stroke ====================== */

void writePenStroke(std::ostream& stream, const Shapes::PenStrokeShape& shape)
{
    stream << "<polyline points=\"";
    writePoints(stream, shape.points());
    stream << "\" fill=\"none\"";
    writeColorAttribute(stream, "stroke", shape.color());
    writeTransformAttribute(stream, shape.scaling(), shape.rotation(), shape.translation());
    writeTypeAttribute(stream, shape.tid());
    stream << "/>\n";
}

/* ====================== text ====================== */

void writeText(std::ostream& stream, const Shapes::TextShape& shape)
{
    const IRenderer::TextFormat& format = shape.getFormat();

    stream << "<text font-size=\"" << format.font_size << '"';
    stream << " data-kabuto-font=\"" << format.font << '"';
    stream << " data-kabuto-overflow=\"" << static_cast<int>(format.overflow_action) << '"';
    stream << " data-kabuto-h-align=\"" << static_cast<int>(format.h_align) << '"';
    stream << " data-kabuto-w-align=\"" << static_cast<int>(format.w_align) << '"';
    stream << " data-kabuto-padding=\"" << format.padding << '"';
    stream << " data-kabuto-line-spacing=\"" << format.line_spacing << '"';
    stream << " data-kabuto-wrap=\"" << (format.wrap ? 1 : 0) << '"';
    writeColorAttribute(stream, "fill", shape.color());
    writeTransformAttribute(stream, shape.scaling(), shape.rotation(), shape.translation());
    writeTypeAttribute(stream, shape.tid());
    stream << '>' << escapeXml(shape.text()) << "</text>\n";
}

/* ====================== image ====================== */

void writeImage(std::ostream& stream, const Shapes::ImageShape& shape)
{
    stream << "<image x=\"-0.5\" y=\"-0.5\" width=\"1\" height=\"1\"";
    stream << " href=\"" << escapeXml(shape.path()) << '"';
    writeTransformAttribute(stream, shape.scaling(), shape.rotation(), shape.translation());
    writeTypeAttribute(stream, shape.tid());
    stream << "/>\n";
}

/* ====================== loaders ====================== */

bool loadRectangleImpl(const SvgElement& element, std::unique_ptr<IDocument::TShape>& out)
{
    if (!matchesType(element, Shapes::RectangleShape::RECTANGLE_SHAPE_ID, "rect"))
    {
        return false;
    }

    const float x      = floatAttribute(element, "x", -0.5F);
    const float y      = floatAttribute(element, "y", -0.5F);
    const float width  = floatAttribute(element, "width", 1.0F);
    const float height = floatAttribute(element, "height", 1.0F);

    if (!std::isfinite(x) ||
        !std::isfinite(y) ||
        !std::isfinite(width) ||
        !std::isfinite(height) ||
        width == 0.0F ||
        height == 0.0F)
    {
        return false;
    }

    auto     shape = std::make_unique<Shapes::RectangleShape>();
    Matrix3F transform;

    if (!parseTransformAttribute(element, transform))
    {
        return false;
    }

    const Matrix3F base = Matrix3F::translation(x + width * 0.5F, y + height * 0.5F) * Matrix3F::scaling(width, height);

    shape->setTransform(transform * base);
    applyColor(element, *shape);
    out = std::move(shape);
    return true;
}

bool loadEllipseImpl(const SvgElement& element, std::unique_ptr<IDocument::TShape>& out)
{
    if (!matchesType(element, Shapes::EllipseShape::ELLIPSE_SHAPE_ID, "ellipse"))
    {
        return false;
    }

    const float cx = floatAttribute(element, "cx", 0.0F);
    const float cy = floatAttribute(element, "cy", 0.0F);
    const float rx = floatAttribute(element, "rx", 0.5F);
    const float ry = floatAttribute(element, "ry", 0.5F);

    if (!std::isfinite(cx) ||
        !std::isfinite(cy) ||
        !std::isfinite(rx) ||
        !std::isfinite(ry) ||
        rx == 0.0F ||
        ry == 0.0F)
    {
        return false;
    }

    auto     shape = std::make_unique<Shapes::EllipseShape>();
    Matrix3F transform;

    if (!parseTransformAttribute(element, transform))
    {
        return false;
    }

    const Matrix3F base = Matrix3F::translation(cx, cy) * Matrix3F::scaling(rx * 2.0F, ry * 2.0F);

    shape->setTransform(transform * base);
    applyColor(element, *shape);
    out = std::move(shape);
    return true;
}

bool loadPolygonImpl(const SvgElement& element, std::unique_ptr<IDocument::TShape>& out)
{
    if (!matchesType(element, Shapes::PolygonShape::POLYGON_SHAPE_ID, "polygon"))
    {
        return false;
    }

    const std::string* points_text = findAttribute(element, "points");
    if (points_text == nullptr)
    {
        return false;
    }

    std::list<Vec2F> points;
    if (!parsePoints(*points_text, points) || points.size() < 3)
    {
        return false;
    }

    auto shape = std::make_unique<Shapes::PolygonShape>(std::move(points));
    if (!applyTransform(element, *shape))
    {
        return false;
    }

    applyColor(element, *shape);
    out = std::move(shape);
    return true;
}

bool loadLineImpl(const SvgElement& element, std::unique_ptr<IDocument::TShape>& out)
{
    if (!matchesType(element, Shapes::LineShape::LINE_SHAPE_ID, "line"))
    {
        return false;
    }

    std::list<Vec2F> points;

    if (const std::string* points_text = findAttribute(element, "points"))
    {
        if (!parsePoints(*points_text, points))
        {
            return false;
        }
    }
    else
    {
        points.emplace_back(floatAttribute(element, "x1", 0.0F), floatAttribute(element, "y1", 0.0F));
        points.emplace_back(floatAttribute(element, "x2", 0.0F), floatAttribute(element, "y2", 0.0F));
    }

    if (points.size() != 2)
    {
        return false;
    }

    auto shape = std::make_unique<Shapes::LineShape>();
    shape->setPoints(points);

    if (!applyTransform(element, *shape))
    {
        return false;
    }

    applyColor(element, *shape);
    out = std::move(shape);
    return true;
}

bool loadBezierImpl(const SvgElement& element, std::unique_ptr<IDocument::TShape>& out)
{
    if (!matchesType(element, Shapes::BezierShape::BEZIER_SHAPE_ID, "path"))
    {
        return false;
    }

    std::vector<Shapes::BezierNode> nodes;
    bool                            closed = false;

    if (const std::string* path = findAttribute(element, "d"))
    {
        if (!parsePath(*path, nodes, closed))
        {
            return false;
        }
    }
    else if (const std::string* points_text = findAttribute(element, "points"))
    {
        std::list<Vec2F> points;
        if (!parsePoints(*points_text, points) || points.empty())
        {
            return false;
        }

        for (const Vec2F& point : points)
        {
            nodes.push_back(Shapes::BezierNode{point, point, point});
        }
    }
    else
    {
        return false;
    }

    auto shape = std::make_unique<Shapes::BezierShape>();
    shape->setNodes(nodes, closed);

    if (!applyTransform(element, *shape))
    {
        return false;
    }

    applyColor(element, *shape);
    out = std::move(shape);
    return true;
}

bool loadPenStrokeImpl(const SvgElement& element, std::unique_ptr<IDocument::TShape>& out)
{
    if (!matchesType(element, Shapes::PenStrokeShape::PEN_STROKE_SHAPE_ID, "polyline"))
    {
        return false;
    }

    const std::string* points_text = findAttribute(element, "points");
    if (points_text == nullptr)
    {
        return false;
    }

    std::list<Vec2F> points;
    if (!parsePoints(*points_text, points))
    {
        return false;
    }

    auto shape = std::make_unique<Shapes::PenStrokeShape>();
    shape->setPoints(points);

    if (!applyTransform(element, *shape))
    {
        return false;
    }

    applyColor(element, *shape);
    out = std::move(shape);
    return true;
}

bool loadTextImpl(const SvgElement& element, std::unique_ptr<IDocument::TShape>& out)
{
    if (!matchesType(element, Shapes::TextShape::TEXT_SHAPE_ID, "text"))
    {
        return false;
    }

    const float x = floatAttribute(element, "x", 0.0F);
    const float y = floatAttribute(element, "y", 0.0F);

    if (!std::isfinite(x) || !std::isfinite(y))
    {
        return false;
    }

    Matrix3F transform;
    if (!parseTransformAttribute(element, transform))
    {
        return false;
    }

    const int font_size = intAttribute(element, "font-size", Shapes::TextShape::DEFAULT_FONT_SIZE);

    IRenderer::FontID font = 0;
    if (const std::string* font_text = findAttribute(element, "data-kabuto-font"))
    {
        std::uint64_t parsed = 0;
        if (!parseUInt64(*font_text, parsed))
        {
            return false;
        }
        font = static_cast<IRenderer::FontID>(parsed);
    }

    auto shape = std::make_unique<Shapes::TextShape>(element.text, font);

    IRenderer::TextFormat format = shape->getFormat();
    format.font_size             = font_size;
    format.overflow_action       = static_cast<IRenderer::TextOverflowAction>(
        std::clamp(intAttribute(element, "data-kabuto-overflow", static_cast<int>(format.overflow_action)),
                   static_cast<int>(IRenderer::TextOverflowAction::CUTBYBOX),
                   static_cast<int>(IRenderer::TextOverflowAction::FONTSIZELESS))
    );
    format.h_align = static_cast<IRenderer::TextHAlign>(
        std::clamp(intAttribute(element, "data-kabuto-h-align", static_cast<int>(format.h_align)),
                   static_cast<int>(IRenderer::TextHAlign::LEFT), static_cast<int>(IRenderer::TextHAlign::CENTER))
    );
    format.w_align = static_cast<IRenderer::TextWAlign>(
        std::clamp(intAttribute(element, "data-kabuto-w-align", static_cast<int>(format.w_align)),
                   static_cast<int>(IRenderer::TextWAlign::TOP), static_cast<int>(IRenderer::TextWAlign::CENTER))
    );
    format.padding      = floatAttribute(element, "data-kabuto-padding", format.padding);
    format.line_spacing = floatAttribute(element, "data-kabuto-line-spacing", format.line_spacing);
    format.wrap         = intAttribute(element, "data-kabuto-wrap", format.wrap ? 1 : 0) != 0;
    shape->setFormat(format);

    shape->setTransform(transform * Matrix3F::translation(x, y));
    applyColor(element, *shape);
    out = std::move(shape);
    return true;
}

bool loadImageImpl(const SvgElement& element, std::unique_ptr<IDocument::TShape>& out)
{
    if (!matchesType(element, Shapes::ImageShape::IMAGE_SHAPE_ID, "image"))
    {
        return false;
    }

    const std::string* href = findAttribute(element, "href");
    if (href == nullptr)
    {
        href = findAttribute(element, "xlink:href");
    }

    if (href == nullptr || href->empty())
    {
        return false;
    }

    const float x      = floatAttribute(element, "x", 0.0F);
    const float y      = floatAttribute(element, "y", 0.0F);
    const float width  = floatAttribute(element, "width", 1.0F);
    const float height = floatAttribute(element, "height", 1.0F);

    if (!std::isfinite(x) ||
        !std::isfinite(y) ||
        !std::isfinite(width) ||
        !std::isfinite(height) ||
        width == 0.0F ||
        height == 0.0F)
    {
        return false;
    }

    Matrix3F transform;
    if (!parseTransformAttribute(element, transform))
    {
        return false;
    }

    auto shape = std::make_unique<Shapes::ImageShape>(*href);

    const Matrix3F base = Matrix3F::translation(x + width * 0.5F, y + height * 0.5F) * Matrix3F::scaling(width, height);

    shape->setTransform(transform * base);
    out = std::move(shape);
    return true;
}

} // namespace

/* ====================== public API ====================== */

void save(const Shapes::RectangleShape& shape, std::ostream& stream)
{
    stream << std::setprecision(std::numeric_limits<float>::max_digits10);
    writeRectangle(stream, shape);
}

void save(const Shapes::EllipseShape& shape, std::ostream& stream)
{
    stream << std::setprecision(std::numeric_limits<float>::max_digits10);
    writeEllipse(stream, shape);
}

void save(const Shapes::PolygonShape& shape, std::ostream& stream)
{
    stream << std::setprecision(std::numeric_limits<float>::max_digits10);
    writePolygon(stream, shape);
}

void save(const Shapes::LineShape& shape, std::ostream& stream)
{
    stream << std::setprecision(std::numeric_limits<float>::max_digits10);
    writeLine(stream, shape);
}

void save(const Shapes::BezierShape& shape, std::ostream& stream)
{
    stream << std::setprecision(std::numeric_limits<float>::max_digits10);
    writeBezier(stream, shape);
}

void save(const Shapes::PenStrokeShape& shape, std::ostream& stream)
{
    stream << std::setprecision(std::numeric_limits<float>::max_digits10);
    writePenStroke(stream, shape);
}

void save(const Shapes::TextShape& shape, std::ostream& stream)
{
    stream << std::setprecision(std::numeric_limits<float>::max_digits10);
    writeText(stream, shape);
}

void save(const Shapes::ImageShape& shape, std::ostream& stream)
{
    stream << std::setprecision(std::numeric_limits<float>::max_digits10);
    writeImage(stream, shape);
}

std::optional<std::unique_ptr<IDocument::TShape>> loadRectangle(std::istream& stream)
{
    return runLoad(stream, loadRectangleImpl);
}

std::optional<std::unique_ptr<IDocument::TShape>> loadEllipse(std::istream& stream)
{
    return runLoad(stream, loadEllipseImpl);
}

std::optional<std::unique_ptr<IDocument::TShape>> loadPolygon(std::istream& stream)
{
    return runLoad(stream, loadPolygonImpl);
}

std::optional<std::unique_ptr<IDocument::TShape>> loadLine(std::istream& stream)
{
    return runLoad(stream, loadLineImpl);
}

std::optional<std::unique_ptr<IDocument::TShape>> loadBezier(std::istream& stream)
{
    return runLoad(stream, loadBezierImpl);
}

std::optional<std::unique_ptr<IDocument::TShape>> loadPenStroke(std::istream& stream)
{
    return runLoad(stream, loadPenStrokeImpl);
}

std::optional<std::unique_ptr<IDocument::TShape>> loadText(std::istream& stream)
{
    return runLoad(stream, loadTextImpl);
}

std::optional<std::unique_ptr<IDocument::TShape>> loadImage(std::istream& stream)
{
    return runLoad(stream, loadImageImpl);
}

} // namespace SVG

} // namespace Kabuto
