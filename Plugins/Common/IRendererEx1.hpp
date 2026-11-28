#pragma once

#include "Interfaces/IRenderer.hpp"
#include "Utils/Vec2F.hpp"

constexpr static const IID IID_VERTEX_RENDERER = 0xFF'FC'FE'30'66'CF'AC'86;

namespace Common
{

class IRendererEx1
{
public:
    struct Vertex
    {
        Vec2F x0;
        Vec2F x1;
        Vec2F x2;
    }; // struct Vertex

    IRendererEx1()          = default;
    virtual ~IRendererEx1() = default;

    virtual void renderVertex(const IRenderer::Color& color, const Vertex& vertex)     = 0;
    virtual void renderVertexLine(const IRenderer::Color& color, const Vertex& vertex) = 0;
    virtual void pushClip(const BoxF& box)                                             = 0;
    virtual void popClip()                                                             = 0;

}; // class IRendererEx1

} // namespace Common
