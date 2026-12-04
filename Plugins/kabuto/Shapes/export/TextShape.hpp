#pragma once

#include "Components.hpp"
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

namespace Kabuto
{

namespace Shapes
{

/**
 * A single block of text. It carries the text itself plus the shared color and
 * text-format components, and is serialized together with the rest of the
 * shapes (font id, font size and the raw text, so multi-line strings survive a
 * round-trip).
 */
class TextShape final : public IDocument::TShape, public Document::ColorComponent, public Document::TextComponent
{
public:
    static constexpr IDocument::TShape::TypeID TEXT_SHAPE_ID = 105;

    static constexpr float DEFAULT_HEIGHT    = 36.0F;
    static constexpr float DEFAULT_WIDTH     = 32.0F;
    static constexpr int   DEFAULT_FONT_SIZE = 28;

    TextShape();
    explicit TextShape(const std::string& text, IRenderer::FontID font_id = 0);
    ~TextShape() override = default;

    static std::unique_ptr<IDocument::TShape> loadFrom(std::istream& stream);
    void                                      saveTo(std::ostream& stream) const;

    const std::string& text() const;
    void               setText(const std::string& text);

    bool                      hitTest(Vec2F const& pos) const override;
    BoxF                      axesAlignedBoundingBox() const override;
    IDocument::TShape::TypeID tid() const override;

    bool processEvent(const IInputPump::Event& event) override;
    void render() override;

    IDocument::TShape::Error queryComponent(IDocument::AShapeComponent::ID     coid,
                                            IDocument::AShapeComponent const** component) const override;
    IDocument::TShape::Error queryComponent(IDocument::AShapeComponent::ID coid,
                                            IDocument::AShapeComponent**   component) override;

private:
    std::string text_;
}; // class TextShape

/* ====================== Implementation ====================== */

inline IRenderer::TextFormat defaultTextFormat(IRenderer::FontID font_id, int font_size)
{
    IRenderer::TextFormat format;
    format.font            = font_id;
    format.font_size       = font_size;
    format.overflow_action = IRenderer::TextOverflowAction::FONTSIZELESS;
    format.h_align         = IRenderer::TextHAlign::LEFT;
    format.w_align         = IRenderer::TextWAlign::TOP;
    format.padding         = 4.0F;
    format.line_spacing    = 1.2F;
    format.wrap            = false;
    return format;
}

inline TextShape::TextShape() = default;

inline TextShape::TextShape(const std::string& text, IRenderer::FontID font_id) : text_(text)
{
    setFormat(defaultTextFormat(font_id, DEFAULT_FONT_SIZE));
    setScaling(Vec2F{DEFAULT_WIDTH, DEFAULT_HEIGHT});
}

inline std::unique_ptr<IDocument::TShape> TextShape::loadFrom(std::istream& stream)
{
    float             scaling_x{};
    float             scaling_y{};
    float             rotation{};
    float             translation_x{};
    float             translation_y{};
    int               red{};
    int               green{};
    int               blue{};
    int               alpha{};
    IRenderer::FontID font_id{};
    int               font_size{};
    std::size_t       text_length{};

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
          font_id >>
          font_size >>
          text_length))
    {
        return nullptr;
    }

    char separator = '\0';
    if (!stream.get(separator))
    {
        return nullptr;
    }

    std::string text(text_length, '\0');
    if (text_length > 0)
    {
        stream.read(text.data(), static_cast<std::streamsize>(text_length));
    }

    auto shape = std::make_unique<TextShape>();
    shape->setScaling(Vec2F{scaling_x, scaling_y});
    shape->setRotation(rotation);
    shape->setTranslation(Vec2F{translation_x, translation_y});
    shape->setColor(IRenderer::Color{static_cast<uint8_t>(std::clamp(red, 0, 255)),
                                     static_cast<uint8_t>(std::clamp(green, 0, 255)),
                                     static_cast<uint8_t>(std::clamp(blue, 0, 255)),
                                     static_cast<uint8_t>(std::clamp(alpha, 0, 255))});
    shape->setText(text);
    shape->setFormat(defaultTextFormat(font_id, font_size));

    return shape;
}

inline void TextShape::saveTo(std::ostream& stream) const
{
    stream << std::setprecision(std::numeric_limits<float>::max_digits10) << scaling().x() << ' ' << scaling().y()
           << ' ' << rotation() << ' ' << translation().x() << ' ' << translation().y() << ' '
           << static_cast<unsigned int>(color().r) << ' ' << static_cast<unsigned int>(color().g) << ' '
           << static_cast<unsigned int>(color().b) << ' ' << static_cast<unsigned int>(color().a) << ' '
           << getFormat().font << ' ' << getFormat().font_size << ' ' << text_.size() << ' ';

    stream.write(text_.data(), static_cast<std::streamsize>(text_.size()));
}

inline const std::string& TextShape::text() const
{
    return text_;
}

inline void TextShape::setText(const std::string& text)
{
    text_ = text;
}

inline bool TextShape::hitTest(Vec2F const& pos) const
{
    return BoxF{-0.5F, -0.5F, 0.5F, 0.5F}.contains(mapGlobalToLocal(pos));
}

inline BoxF TextShape::axesAlignedBoundingBox() const
{
    const Vec2F vertex1{transform().transformPoint(Vec2F{-0.5F, -0.5F})};
    const Vec2F vertex2{transform().transformPoint(Vec2F{-0.5F, +0.5F})};
    const Vec2F vertex3{transform().transformPoint(Vec2F{+0.5F, -0.5F})};
    const Vec2F vertex4{transform().transformPoint(Vec2F{+0.5F, +0.5F})};

    return BoxF{std::min({vertex1.x(), vertex2.x(), vertex3.x(), vertex4.x()}),
                std::min({vertex1.y(), vertex2.y(), vertex3.y(), vertex4.y()}),
                std::max({vertex1.x(), vertex2.x(), vertex3.x(), vertex4.x()}),
                std::max({vertex1.y(), vertex2.y(), vertex3.y(), vertex4.y()})};
}

inline IDocument::TShape::TypeID TextShape::tid() const
{
    return TEXT_SHAPE_ID;
}

inline bool TextShape::processEvent(const IInputPump::Event& /*event*/)
{
    ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "TextShape can't process events\n");
    return false;
}

inline void TextShape::render()
{
    if (text_.empty())
    {
        return;
    }

    IRenderer*                   renderer{};
    const ApplicationCore::Error error =
        ApplicationCore::instance().queryInterface(IID_RENDERER, reinterpret_cast<void**>(&renderer));

    if (error != ApplicationCore::Error::SUCCESS || renderer == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "TextShape can't find the renderer\n");
        return;
    }

    const Vec2F center = mapLocalToGlobal(Vec2F{});
    const Vec2F x_axis = mapLocalToGlobal(Vec2F{1.0F, 0.0F}) - center;
    const Vec2F y_axis = mapLocalToGlobal(Vec2F{0.0F, 1.0F}) - center;

    BoxF to_render{
        Vec2F{x_axis.len(), y_axis.len()}
    };
    to_render.setCenter(center);
    renderer->renderText(color(), to_render, text_, getFormat(), std::atan2(x_axis.y(), x_axis.x()));

    assert(children().empty());
}

inline IDocument::TShape::Error TextShape::queryComponent(IDocument::AShapeComponent::ID     coid,
                                                          IDocument::AShapeComponent const** component) const
{
    if (component == nullptr)
    {
        return IDocument::TShape::Error::INVALID_ARGS;
    }

    switch (coid)
    {
        case Document::ColorComponent::COID:
        {
            *component = static_cast<Document::ColorComponent const*>(this);
            return IDocument::TShape::Error::SUCCESS;
        }
        case Document::TextComponent::COID:
        {
            *component = static_cast<Document::TextComponent const*>(this);
            return IDocument::TShape::Error::SUCCESS;
        }
        default:
            break;
    }

    *component = nullptr;
    return IDocument::TShape::Error::COMPONENT_NOT_FOUND;
}

inline IDocument::TShape::Error TextShape::queryComponent(IDocument::AShapeComponent::ID coid,
                                                          IDocument::AShapeComponent**   component)
{
    if (component == nullptr)
    {
        return IDocument::TShape::Error::INVALID_ARGS;
    }

    switch (coid)
    {
        case Document::ColorComponent::COID:
        {
            *component = static_cast<Document::ColorComponent*>(this);
            return IDocument::TShape::Error::SUCCESS;
        }
        case Document::TextComponent::COID:
        {
            *component = static_cast<Document::TextComponent*>(this);
            return IDocument::TShape::Error::SUCCESS;
        }
        default:
            break;
    }

    *component = nullptr;
    return IDocument::TShape::Error::COMPONENT_NOT_FOUND;
}

} // namespace Shapes

} // namespace Kabuto
