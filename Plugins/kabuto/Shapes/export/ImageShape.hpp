#pragma once

#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDocument.hpp"
#include "Interfaces/IInputPump.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Utils/BoxF.hpp"
#include "Utils/Matrix3F.hpp"
#include "Utils/Vec2F.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <istream>
#include <limits>
#include <memory>
#include <ostream>
#include <string>
#include <utility>

namespace Kabuto
{

namespace Shapes
{

/**
 * An image placed on the canvas.
 *
 * The shape stores the path of the source file, so documents and history
 * snapshots stay independent of runtime texture identifiers. The texture is
 * (re)loaded lazily through IRenderer whenever the shape is created or read
 * from a stream.
 */
class ImageShape final : public IDocument::TShape
{
public:
    static constexpr IDocument::TShape::TypeID IMAGE_SHAPE_ID = 106;

    ImageShape();
    explicit ImageShape(std::string path);
    ~ImageShape() override = default;

    static std::unique_ptr<IDocument::TShape> loadFrom(std::istream& stream);
    void                                      saveTo(std::ostream& stream) const;

    const std::string&   path() const;
    IRenderer::TextureID texture() const;

    bool processEvent(IInputPump::Event const& event) override;
    void render() override;

    bool                      hitTest(Vec2F const& pos) const override;
    BoxF                      axesAlignedBoundingBox() const override;
    IDocument::TShape::TypeID tid() const override;

    IDocument::TShape::Error queryComponent(IDocument::AShapeComponent::ID coid,
                                            IDocument::AShapeComponent**   component) override;
    IDocument::TShape::Error queryComponent(IDocument::AShapeComponent::ID     coid,
                                            IDocument::AShapeComponent const** component) const override;

private:
    void loadTexture();

    std::string          path_;
    IRenderer::TextureID texture_        = 0;
    bool                 texture_loaded_ = false;
}; // class ImageShape

/* ====================== Implementation ====================== */

inline ImageShape::ImageShape() = default;

inline ImageShape::ImageShape(std::string path) : path_(std::move(path))
{
    loadTexture();
}

inline const std::string& ImageShape::path() const
{
    return path_;
}

inline IRenderer::TextureID ImageShape::texture() const
{
    return texture_;
}

inline void ImageShape::loadTexture()
{
    texture_        = 0;
    texture_loaded_ = true;

    if (path_.empty())
    {
        return;
    }

    IRenderer*                   renderer{};
    const ApplicationCore::Error error =
        ApplicationCore::instance().queryInterface(IID_RENDERER, reinterpret_cast<void**>(&renderer));

    if (error != ApplicationCore::Error::SUCCESS || renderer == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "ImageShape can't find the renderer\n");
        return;
    }

    const std::optional<IRenderer::TextureID> texture = renderer->loadTexture(path_);
    if (!texture)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "ImageShape can't load texture '%s'\n", path_.c_str());
        return;
    }

    texture_ = *texture;
}

inline std::unique_ptr<IDocument::TShape> ImageShape::loadFrom(std::istream& stream)
{
    constexpr std::size_t MAX_PATH_LENGTH = 1'000'000;

    float       scaling_x{};
    float       scaling_y{};
    float       rotation{};
    float       translation_x{};
    float       translation_y{};
    std::size_t path_length{};

    if (!(stream >> scaling_x >> scaling_y >> rotation >> translation_x >> translation_y >> path_length))
    {
        return nullptr;
    }

    if (!std::isfinite(scaling_x) ||
        !std::isfinite(scaling_y) ||
        !std::isfinite(rotation) ||
        !std::isfinite(translation_x) ||
        !std::isfinite(translation_y) ||
        path_length > MAX_PATH_LENGTH)
    {
        return nullptr;
    }

    char separator = '\0';
    if (!stream.get(separator))
    {
        return nullptr;
    }

    std::string path(path_length, '\0');
    if (path_length > 0 && !stream.read(path.data(), static_cast<std::streamsize>(path_length)))
    {
        return nullptr;
    }

    auto shape = std::make_unique<ImageShape>(std::move(path));
    shape->setScaling(Vec2F{scaling_x, scaling_y});
    shape->setRotation(rotation);
    shape->setTranslation(Vec2F{translation_x, translation_y});

    return shape;
}

inline void ImageShape::saveTo(std::ostream& stream) const
{
    stream << std::setprecision(std::numeric_limits<float>::max_digits10) << scaling().x() << ' ' << scaling().y()
           << ' ' << rotation() << ' ' << translation().x() << ' ' << translation().y() << ' ' << path_.size() << ' ';

    stream.write(path_.data(), static_cast<std::streamsize>(path_.size()));
}

inline bool ImageShape::processEvent(IInputPump::Event const& /*event*/)
{
    ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "ImageShape can't process events\n");
    return false;
}

inline void ImageShape::render()
{
    if (!texture_loaded_)
    {
        loadTexture();
    }

    if (texture_ == 0)
    {
        return;
    }

    IRenderer*                   renderer{};
    const ApplicationCore::Error error =
        ApplicationCore::instance().queryInterface(IID_RENDERER, reinterpret_cast<void**>(&renderer));

    if (error != ApplicationCore::Error::SUCCESS || renderer == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "ImageShape can't find the renderer\n");
        return;
    }

    const Vec2F center = mapLocalToGlobal(Vec2F{});
    const Vec2F x_axis = mapLocalToGlobal(Vec2F{1.0F, 0.0F}) - center;
    const Vec2F y_axis = mapLocalToGlobal(Vec2F{0.0F, 1.0F}) - center;

    BoxF to_render{
        Vec2F{x_axis.len(), y_axis.len()}
    };
    to_render.setCenter(center);
    renderer->renderTexture(texture_, to_render, std::atan2(x_axis.y(), x_axis.x()));

    assert(children().empty());
}

inline bool ImageShape::hitTest(Vec2F const& pos) const
{
    return BoxF{-0.5F, -0.5F, 0.5F, 0.5F}.contains(mapGlobalToLocal(pos));
}

inline BoxF ImageShape::axesAlignedBoundingBox() const
{
    Vec2F const vertex1{transform().transformPoint(Vec2F{-0.5F, -0.5F})};
    Vec2F const vertex2{transform().transformPoint(Vec2F{-0.5F, +0.5F})};
    Vec2F const vertex3{transform().transformPoint(Vec2F{+0.5F, -0.5F})};
    Vec2F const vertex4{transform().transformPoint(Vec2F{+0.5F, +0.5F})};

    return BoxF{std::min({vertex1.x(), vertex2.x(), vertex3.x(), vertex4.x()}),
                std::min({vertex1.y(), vertex2.y(), vertex3.y(), vertex4.y()}),
                std::max({vertex1.x(), vertex2.x(), vertex3.x(), vertex4.x()}),
                std::max({vertex1.y(), vertex2.y(), vertex3.y(), vertex4.y()})};
}

inline IDocument::TShape::TypeID ImageShape::tid() const
{
    return IMAGE_SHAPE_ID;
}

inline IDocument::TShape::Error ImageShape::queryComponent(IDocument::AShapeComponent::ID /*coid*/,
                                                           IDocument::AShapeComponent** component)
{
    if (component == nullptr)
    {
        return IDocument::TShape::Error::INVALID_ARGS;
    }

    *component = nullptr;
    return IDocument::TShape::Error::COMPONENT_NOT_FOUND;
}

inline IDocument::TShape::Error ImageShape::queryComponent(IDocument::AShapeComponent::ID /*coid*/,
                                                           IDocument::AShapeComponent const** component) const
{
    if (component == nullptr)
    {
        return IDocument::TShape::Error::INVALID_ARGS;
    }

    *component = nullptr;
    return IDocument::TShape::Error::COMPONENT_NOT_FOUND;
}

} // namespace Shapes

} // namespace Kabuto
