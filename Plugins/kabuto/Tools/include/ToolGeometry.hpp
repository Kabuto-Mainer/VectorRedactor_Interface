#pragma once

#include "Interfaces/IDocument.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Utils/Vec2F.hpp"
#include "export/Components.hpp"
#include "export/ICamera.hpp"

namespace Kabuto
{

namespace Tools
{

/**
 * The camera stores only the view scale and shift, so a document point is
 * mapped to the screen exactly as the document node does it: shift + scale * p.
 */
inline Vec2F cameraToGlobal(const ICamera& camera, const Vec2F& doc_pos)
{
    return camera.shift() + doc_pos.cwiseProduct(camera.scale());
}

inline Vec2F cameraToLocal(const ICamera& camera, const Vec2F& global_pos)
{
    return camera.mapGlobalToLocal(global_pos);
}

inline void applyColor(IDocument::TShape& shape, const IRenderer::Color& color)
{
    IDocument::AShapeComponent* component = nullptr;
    if (shape.queryComponent(Document::ColorComponent::COID, &component) == IDocument::TShape::Error::SUCCESS &&
        component != nullptr)
    {
        static_cast<Document::ColorComponent*>(component)->setColor(color);
    }
}

}; // namespace Tools

}; // namespace Kabuto
