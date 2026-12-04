#pragma once

#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDocument.hpp"
#include "Interfaces/IRenderer.hpp"
#include "PolygonComponent.hpp"
#include "Utils/BoxF.hpp"
#include "Utils/Vec2F.hpp"

#include <algorithm>
#include <cstdint>
#include <iomanip>
#include <istream>
#include <iterator>
#include <limits>
#include <list>
#include <memory>
#include <ostream>

namespace Kabuto
{

namespace Shapes
{

/**
 * Helpers shared by the shapes built on PolygonComponent. They are free
 * functions on purpose: a shape must be composed of the base class and
 * components only, so the common code lives here instead of in a shape base.
 */

constexpr float POINTS_HIT_TOLERANCE = 6.0F;
constexpr float POINTS_MIN_EXTENT    = 4.0F;

/** Document-space points normalized into the local [-0.5, 0.5] square. */
struct NormalizedPoints
{
    std::list<Vec2F> local;
    Vec2F            center;
    Vec2F            size;
}; // struct NormalizedPoints

inline NormalizedPoints normalizeDocPoints(const std::list<Vec2F>& doc_points)
{
    NormalizedPoints normalized;
    normalized.center = Vec2F{};
    normalized.size   = Vec2F{POINTS_MIN_EXTENT, POINTS_MIN_EXTENT};

    if (doc_points.empty())
    {
        return normalized;
    }

    float min_x = doc_points.front().x();
    float max_x = min_x;
    float min_y = doc_points.front().y();
    float max_y = min_y;

    for (const Vec2F& point : doc_points)
    {
        min_x = std::min(min_x, point.x());
        max_x = std::max(max_x, point.x());
        min_y = std::min(min_y, point.y());
        max_y = std::max(max_y, point.y());
    }

    const float width  = std::max(max_x - min_x, POINTS_MIN_EXTENT);
    const float height = std::max(max_y - min_y, POINTS_MIN_EXTENT);

    normalized.center = Vec2F{(min_x + max_x) * 0.5F, (min_y + max_y) * 0.5F};
    normalized.size   = Vec2F{width, height};

    for (const Vec2F& point : doc_points)
    {
        normalized.local.emplace_back((point.x() - normalized.center.x()) / width,
                                      (point.y() - normalized.center.y()) / height);
    }

    return normalized;
}

/** Writes the transform, color and points of a point-based shape. */
template<typename Shape>
void savePointsShape(std::ostream& stream, const Shape& shape)
{
    stream << std::setprecision(std::numeric_limits<float>::max_digits10) << shape.scaling().x() << ' '
           << shape.scaling().y() << ' ' << shape.rotation() << ' ' << shape.translation().x() << ' '
           << shape.translation().y() << ' ' << static_cast<unsigned int>(shape.color().r) << ' '
           << static_cast<unsigned int>(shape.color().g) << ' ' << static_cast<unsigned int>(shape.color().b) << ' '
           << static_cast<unsigned int>(shape.color().a) << ' ' << shape.points().size();

    for (const Vec2F& point : shape.points())
    {
        stream << ' ' << point.x() << ' ' << point.y();
    }
}

/** Reads the shared format and constructs a default shape of type `Shape`. */
template<typename Shape>
std::unique_ptr<IDocument::TShape> loadPointsShape(std::istream& stream, std::size_t min_points = 1)
{
    constexpr std::size_t MAX_POINTS = 1'000'000;

    float       scaling_x{};
    float       scaling_y{};
    float       rotation{};
    float       translation_x{};
    float       translation_y{};
    int         red{};
    int         green{};
    int         blue{};
    int         alpha{};
    std::size_t point_count{};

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
          point_count))
    {
        return nullptr;
    }

    if (point_count < min_points || point_count > MAX_POINTS)
    {
        return nullptr;
    }

    std::list<Vec2F> points;
    for (std::size_t i = 0; i < point_count; ++i)
    {
        float x{};
        float y{};

        if (!(stream >> x >> y))
        {
            return nullptr;
        }

        points.emplace_back(x, y);
    }

    auto shape = std::make_unique<Shape>();
    shape->setPoints(points);
    shape->setScaling(Vec2F{scaling_x, scaling_y});
    shape->setRotation(rotation);
    shape->setTranslation(Vec2F{translation_x, translation_y});
    shape->setColor(IRenderer::Color{static_cast<uint8_t>(std::clamp(red, 0, 255)),
                                     static_cast<uint8_t>(std::clamp(green, 0, 255)),
                                     static_cast<uint8_t>(std::clamp(blue, 0, 255)),
                                     static_cast<uint8_t>(std::clamp(alpha, 0, 255))});

    return shape;
}

/** Renders a point-based shape as a chain of line segments (or a dot). */
template<typename Shape>
void renderPointsShape(const Shape& shape)
{
    if (shape.points().empty())
    {
        return;
    }

    IRenderer*                   renderer{};
    const ApplicationCore::Error error =
        ApplicationCore::instance().queryInterface(IID_RENDERER, reinterpret_cast<void**>(&renderer));

    if (error != ApplicationCore::Error::SUCCESS || renderer == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Points shape can't find the renderer\n");
        return;
    }

    if (shape.points().size() == 1)
    {
        const Vec2F point = shape.mapLocalToGlobal(shape.points().front());
        renderer->renderEllipse(shape.color(),
                                BoxF{point.x() - 2.0F, point.y() - 2.0F, point.x() + 2.0F, point.y() + 2.0F});
        return;
    }

    auto previous = shape.points().begin();
    for (auto current = std::next(previous); current != shape.points().end(); ++current)
    {
        renderer->renderLine(shape.color(), shape.mapLocalToGlobal(*previous), shape.mapLocalToGlobal(*current));
        previous = current;
    }
}

} // namespace Shapes

} // namespace Kabuto
