#pragma once

#include "Interfaces/IID.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Utils/Vec2F.hpp"

#include <optional>

namespace Kabuto
{

constexpr static const IID IID_ITEXTURE_INFO = 0xFF'FC'FE'30'67'9A'3B'14;

/**
 * Renderer extension that reports metadata of loaded textures.
 *
 * IRenderer intentionally exposes only drawing primitives, so this interface
 * lives next to the SDL3 engine implementation. Tools that need the original
 * image dimensions (for example, to preserve the aspect ratio while placing
 * an image) query it from the application core.
 */
class ITextureInfo
{
public:
    ITextureInfo()          = default;
    virtual ~ITextureInfo() = default;

    ITextureInfo(const ITextureInfo&)            = delete;
    ITextureInfo(ITextureInfo&&)                 = delete;
    ITextureInfo& operator=(const ITextureInfo&) = delete;
    ITextureInfo& operator=(ITextureInfo&&)      = delete;

    /** Returns the pixel size of a loaded texture, or nullopt if it is unknown. */
    virtual std::optional<Vec2F> textureSize(IRenderer::TextureID texture) const = 0;
}; // class ITextureInfo

} // namespace Kabuto
