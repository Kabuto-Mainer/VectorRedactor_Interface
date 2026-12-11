#include "export/Polygon.hpp"

#include <cmath>
#include <cstddef>
#include <limits>

namespace Kabuto
{

namespace Shapes
{

namespace
{

constexpr std::size_t MIN_POINTS                  = 3;
constexpr float       DEGENERATE_TRIANGLE_EPSILON = 1e-6F;

void resetTesselator(TESStesselator*& tesselator)
{
    if (tesselator != nullptr)
    {
        tessDeleteTess(tesselator);
    }

    tesselator = tessNewTess(nullptr);
}

} // namespace

PolygonShape::~PolygonShape()
{
    if (tesselator_ != nullptr)
    {
        tessDeleteTess(tesselator_);
    }
}

const std::vector<PolygonShape::Vertex>& PolygonShape::vertex() const
{
    if (tessellated_version_ != version())
    {
        update();
    }

    return vertex_;
}

bool PolygonShape::contains(const Vec2F& local_point) const
{
    for (const Vertex& triangle : vertex())
    {
        if (triangle.hitTest(local_point))
        {
            return true;
        }
    }

    return false;
}

void PolygonShape::update() const
{
    vertex_.clear();
    tessellated_version_ = version();

    if (points().size() < MIN_POINTS || points().size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        return;
    }

    if (tesselator_ == nullptr)
    {
        tesselator_ = tessNewTess(nullptr);
        if (tesselator_ == nullptr)
        {
            return;
        }
    }

    coords_.clear();
    coords_.reserve(points().size() * 2);
    for (const Vec2F& point : points())
    {
        coords_.push_back(point.x());
        coords_.push_back(point.y());
    }

    tessAddContour(tesselator_, 2, coords_.data(), sizeof(float) * 2, static_cast<int>(points().size()));

    if (!tessTesselate(tesselator_, TESS_WINDING_NONZERO, TESS_POLYGONS, 3, 2, nullptr))
    {
        /* libtess2 keeps its failure status until a new tesselator is created. */
        resetTesselator(tesselator_);
        return;
    }

    const float* verts  = tessGetVertices(tesselator_);
    const int*   elems  = tessGetElements(tesselator_);
    const int    nelems = tessGetElementCount(tesselator_);

    if (verts == nullptr || elems == nullptr || nelems <= 0)
    {
        return;
    }

    vertex_.reserve(static_cast<std::size_t>(nelems));

    for (int i = 0; i < nelems; ++i)
    {
        const int* tri = &elems[i * 3];
        if (tri[0] == TESS_UNDEF || tri[1] == TESS_UNDEF || tri[2] == TESS_UNDEF)
        {
            continue;
        }

        Vertex vertex{};

        vertex.x0.setX(verts[tri[0] * 2]);
        vertex.x0.setY(verts[tri[0] * 2 + 1]);

        vertex.x1.setX(verts[tri[1] * 2]);
        vertex.x1.setY(verts[tri[1] * 2 + 1]);

        vertex.x2.setX(verts[tri[2] * 2]);
        vertex.x2.setY(verts[tri[2] * 2 + 1]);

        vertex_.push_back(vertex);
    }
}

bool PolygonShape::Vertex::hitTest(const Vec2F& point) const
{
    const Vec2F first_edge  = x1 - x0;
    const Vec2F second_edge = x2 - x1;
    const Vec2F third_edge  = x0 - x2;

    const float area = first_edge.dot((x2 - x0).ortogonal());
    if (std::abs(area) <= DEGENERATE_TRIANGLE_EPSILON)
    {
        return false;
    }

    const float c0 = first_edge.dot((point - x0).ortogonal());
    const float c1 = second_edge.dot((point - x1).ortogonal());
    const float c2 = third_edge.dot((point - x2).ortogonal());

    const bool has_negative = (c0 < 0.0F) || (c1 < 0.0F) || (c2 < 0.0F);
    const bool has_positive = (c0 > 0.0F) || (c1 > 0.0F) || (c2 > 0.0F);

    return !(has_negative && has_positive);
}

} // namespace Shapes

} // namespace Kabuto
