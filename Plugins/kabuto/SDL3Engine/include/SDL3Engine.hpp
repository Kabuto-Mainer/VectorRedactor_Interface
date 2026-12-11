#pragma once

#include "Common/IRendererEx1.hpp"
#include "Interfaces/IInputPump.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/Package.hpp"
#include "Utils/BoxF.hpp"
#include "Utils/Vec2F.hpp"
#include "export/ITextureInfo.hpp"

#include <SDL3/SDL_render.h>
#include <SDL3/SDL_video.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <cstddef>
#include <list>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

extern "C" InitPackageFunc INIT_PACKAGE_FUNC_NAME;

namespace Kabuto
{

namespace Engine
{

class SDL3Engine final : public IRenderer, public IInputPump, public Common::IRendererEx1, public ITextureInfo
{
private:
    struct Font
    {
        std::string                        path;
        std::unordered_map<int, TTF_Font*> instances;
    };

    struct TextCacheKey
    {
        FontID             font      = 0;
        int                font_size = 0;
        std::string        text;
        Color              color;
        TextHAlign         h_align         = TextHAlign::LEFT;
        TextOverflowAction overflow_action = TextOverflowAction::CUTBYBOX;
        float              line_spacing    = 0.0F;
        bool               wrap            = false;
        int                max_width       = 0;
        int                max_height      = 0;

        bool operator==(const TextCacheKey& other) const
        {
            return font == other.font &&
                   font_size == other.font_size &&
                   text == other.text &&
                   color.r == other.color.r &&
                   color.g == other.color.g &&
                   color.b == other.color.b &&
                   color.a == other.color.a &&
                   h_align == other.h_align &&
                   overflow_action == other.overflow_action &&
                   line_spacing == other.line_spacing &&
                   wrap == other.wrap &&
                   max_width == other.max_width &&
                   max_height == other.max_height;
        }
    };

    struct TextCacheKeyHash
    {
        std::size_t operator()(const TextCacheKey& key) const;
    };

    struct CachedText
    {
        SDL_Texture* texture = nullptr;
        int          width   = 0;
        int          height  = 0;
    };

    using TextCacheList = std::list<std::pair<TextCacheKey, CachedText>>;

    SDL_Window*   window_   = nullptr;
    SDL_Renderer* renderer_ = nullptr;

    std::vector<SDL_Rect> clip_stack_;

    TextureID next_texture_id_ = 1;
    FontID    next_font_id_    = 1;

    std::unordered_map<TextureID, SDL_Texture*> textures_;
    std::unordered_map<FontID, Font>            fonts_;

    std::unordered_map<std::string, TextureID> texture_by_name_;
    std::unordered_map<std::string, FontID>    font_by_name_;

    std::size_t text_cache_capacity_ = 0;

    TextCacheList                                                               text_cache_list_;
    std::unordered_map<TextCacheKey, TextCacheList::iterator, TextCacheKeyHash> text_cache_map_;

    SDL3Engine();
    ~SDL3Engine() override;

    void        openWindow(const Vec2F& size, int logical_width, int logical_height);
    void        closeWindow();
    void        setRenderColor(const Color& color);
    void        drawPolygon(const std::vector<Vec2F>& points, const Color& color, bool filled);
    TTF_Font*   fontInstance(FontID font_id, int size);
    CachedText* findCachedText(const TextCacheKey& key);
    void        storeCachedText(const TextCacheKey& key, SDL_Texture* texture, int width, int height);

public:
    SDL3Engine(const SDL3Engine&)            = delete;
    SDL3Engine(SDL3Engine&&)                 = delete;
    SDL3Engine& operator=(const SDL3Engine&) = delete;
    SDL3Engine& operator=(SDL3Engine&&)      = delete;

    static SDL3Engine& instance();

    bool isValid() const;

    /* from IRenderer */

    std::optional<TextureID> loadTexture(const std::string& filename) override;
    std::optional<FontID>    loadFont(const std::string& filename) override;

    void renderRect(const Color& color, const BoxF& box, float angle = 0) override;
    void renderRectLines(const Color& color, const BoxF& box, float angle = 0) override;
    void renderTexture(const TextureID& texture, const BoxF& box, float angle = 0) override;
    void renderEllipse(const Color& color, const BoxF& box, float angle = 0) override;
    void renderEllipseLines(const Color& color, const BoxF& box, float angle = 0) override;
    void renderLine(const Color& color, const Vec2F& origin, const Vec2F& end) override;
    void renderVector(const Color& color, const Vec2F& origin, const Vec2F& vector) override;
    void renderPixel(const Color& color, const Vec2F& pos) override;

    void update() override;
    void clear() override;
    void renderText(const Color& color, const BoxF& box, const std::string& text, const TextFormat& format,
                    float angle = 0) override;

    /* from IRendererEx1 */

    void pushClip(const BoxF& box) override;
    void popClip() override;

    void renderVertex(const Color& color, const Vertex& vertex) override;
    void renderVertexLine(const Color& color, const Vertex& vertex) override;

    /* from IInputPump */

    std::optional<Event> pollEvent() override;

    /* from ITextureInfo */

    std::optional<Vec2F> textureSize(IRenderer::TextureID texture) const override;
}; // class SDL3Engine

}; // namespace Engine

}; // namespace Kabuto
