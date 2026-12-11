#pragma once

#include "Common/IPalette.hpp"
#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDocument.hpp"
#include "Interfaces/IInputPump.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/IToolManager.hpp"
#include "ToolGeometry.hpp"
#include "ToolsConfig.hpp"
#include "Utils/BoxF.hpp"
#include "Utils/Matrix3F.hpp"
#include "Utils/TObject.hpp"
#include "Utils/Vec2F.hpp"
#include "export/ICamera.hpp"
#include "export/IHistory.hpp"
#include "export/TextShape.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <variant>

namespace Kabuto
{

namespace Tools
{

/**
 * Creates and edits Shapes::TextShape. A click on empty canvas starts a new
 * text block, a click on an existing text block continues editing it. Escape
 * or activating another tool finishes the edit; an empty block is removed.
 */
class TextTool final : public IToolManager::ATool
{
public:
    static constexpr IToolManager::ATool::ID ID = 12;

    TextTool(IDocument& document, IHistory& history, Common::IPalette& palette, ICamera& camera, IRenderer& renderer,
             IRenderer::FontID font_id, TextSettings settings = {});
    ~TextTool() override = default;

    TextTool(const TextTool&)            = delete;
    TextTool(TextTool&&)                 = delete;
    TextTool& operator=(const TextTool&) = delete;
    TextTool& operator=(TextTool&&)      = delete;

    IToolManager::ATool::ID id() const override;
    bool                    processEvent(const IInputPump::Event& event) override;
    void                    enable() override;
    void                    disable() override;

    void render();

private:
    Shapes::TextShape* activeShape() const;
    bool               finishEditing();

    void insertChar(char symbol);
    void eraseBeforeCaret();
    void eraseAtCaret();
    void recalculateBounds(Shapes::TextShape& shape);

    static std::optional<char> keyToChar(IInputPump::EventKeyboard key);

    IDocument&        document_;
    IHistory&         history_;
    Common::IPalette& palette_;
    ICamera&          camera_;
    IRenderer&        renderer_;
    IRenderer::FontID font_id_;
    TextSettings      settings_;

    TObject::ID editing_shape_id_ = 0;
    std::size_t caret_pos_        = 0;
    bool        created_          = false;
    bool        dirty_            = false;
}; // class TextTool

/* ====================== Implementation ====================== */

inline TextTool::TextTool(IDocument& document, IHistory& history, Common::IPalette& palette, ICamera& camera,
                          IRenderer& renderer, IRenderer::FontID font_id, TextSettings settings) :
    document_(document), history_(history), palette_(palette), camera_(camera), renderer_(renderer), font_id_(font_id),
    settings_(settings)
{
}

inline IToolManager::ATool::ID TextTool::id() const
{
    return ID;
}

inline void TextTool::enable()
{
}

inline void TextTool::disable()
{
    finishEditing();
}

inline Shapes::TextShape* TextTool::activeShape() const
{
    if (editing_shape_id_ == 0)
    {
        return nullptr;
    }

    return dynamic_cast<Shapes::TextShape*>(ApplicationCore::instance().findObject(editing_shape_id_));
}

inline bool TextTool::finishEditing()
{
    if (editing_shape_id_ == 0)
    {
        return false;
    }

    Shapes::TextShape* shape = activeShape();
    const bool         empty = shape == nullptr || shape->text().empty();

    if (empty && created_ && shape != nullptr)
    {
        document_.removeShape(editing_shape_id_);
    }
    else if (dirty_)
    {
        history_.commit();
    }

    editing_shape_id_ = 0;
    caret_pos_        = 0;
    created_          = false;
    dirty_            = false;

    return true;
}

inline void TextTool::recalculateBounds(Shapes::TextShape& shape)
{
    const int   font_size = std::max(shape.getFormat().font_size, 1);
    const float padding   = std::max(shape.getFormat().padding, 0.0F);

    std::size_t line_count = 1;
    std::size_t max_chars  = 0;
    std::size_t line_chars = 0;

    for (char symbol : shape.text())
    {
        if (symbol == '\n')
        {
            ++line_count;
            max_chars  = std::max(max_chars, line_chars);
            line_chars = 0;
        }
        else
        {
            ++line_chars;
        }
    }
    max_chars = std::max(max_chars, line_chars);

    const float char_width  = static_cast<float>(font_size) * settings_.char_width_factor;
    const float line_height = static_cast<float>(font_size) * settings_.line_spacing;

    const float desired_width =
        std::max(settings_.min_width, static_cast<float>(max_chars) * char_width + 2.0F * padding);
    const float desired_height =
        std::max(settings_.min_height, static_cast<float>(line_count) * line_height + 2.0F * padding);

    const Vec2F old_top_left = shape.transform().transformPoint(Vec2F{-0.5F, -0.5F});
    shape.setScaling(Vec2F{desired_width, desired_height});
    const Vec2F new_top_left = shape.transform().transformPoint(Vec2F{-0.5F, -0.5F});

    shape.setTranslation(shape.translation() + (old_top_left - new_top_left));
}

inline void TextTool::insertChar(char symbol)
{
    Shapes::TextShape* shape = activeShape();
    if (shape == nullptr)
    {
        return;
    }

    std::string text = shape->text();
    caret_pos_       = std::min(caret_pos_, text.size());
    text.insert(caret_pos_, 1, symbol);
    ++caret_pos_;

    shape->setText(text);
    recalculateBounds(*shape);
    dirty_ = true;
}

inline void TextTool::eraseBeforeCaret()
{
    Shapes::TextShape* shape = activeShape();
    if (shape == nullptr || caret_pos_ == 0)
    {
        return;
    }

    std::string text = shape->text();
    if (caret_pos_ <= text.size())
    {
        text.erase(caret_pos_ - 1, 1);
        --caret_pos_;

        shape->setText(text);
        recalculateBounds(*shape);
        dirty_ = true;
    }
}

inline void TextTool::eraseAtCaret()
{
    Shapes::TextShape* shape = activeShape();
    if (shape == nullptr)
    {
        return;
    }

    std::string text = shape->text();
    if (caret_pos_ < text.size())
    {
        text.erase(caret_pos_, 1);

        shape->setText(text);
        recalculateBounds(*shape);
        dirty_ = true;
    }
}

inline std::optional<char> TextTool::keyToChar(IInputPump::EventKeyboard key)
{
    using Key  = IInputPump::EventKeyboard::Key;
    using Mode = IInputPump::EventKeyboard::Modifier;

    const bool shift = key.hasModifiers(Mode::LEFT_SHIFT) || key.hasModifiers(Mode::RIGHT_SHIFT);
    const Key  code  = key.key();

    if (code >= Key::A && code <= Key::Z)
    {
        const int offset = static_cast<int>(code) - static_cast<int>(Key::A);
        return static_cast<char>((shift ? 'A' : 'a') + offset);
    }

    switch (code)
    {
        case Key::NUM_1:
            return shift ? '!' : '1';
        case Key::NUM_2:
            return shift ? '@' : '2';
        case Key::NUM_3:
            return shift ? '#' : '3';
        case Key::NUM_4:
            return shift ? '$' : '4';
        case Key::NUM_5:
            return shift ? '%' : '5';
        case Key::NUM_6:
            return shift ? '^' : '6';
        case Key::NUM_7:
            return shift ? '&' : '7';
        case Key::NUM_8:
            return shift ? '*' : '8';
        case Key::NUM_9:
            return shift ? '(' : '9';
        case Key::NUM_0:
            return shift ? ')' : '0';

        case Key::SPACE:
            return ' ';
        case Key::TAB:
            return '\t';
        case Key::ENTER:
            return '\n';

        case Key::MINUS:
            return shift ? '_' : '-';
        case Key::EQUALS:
            return shift ? '+' : '=';
        case Key::LEFTBRACKET:
            return shift ? '{' : '[';
        case Key::RIGHTBRACKET:
            return shift ? '}' : ']';
        case Key::BACKSLASH:
            return shift ? '|' : '\\';
        case Key::NONUSHASH:
            return shift ? '~' : '#';
        case Key::SEMICOLON:
            return shift ? ':' : ';';
        case Key::APOSTROPHE:
            return shift ? '"' : '\'';
        case Key::COMMA:
            return shift ? '<' : ',';
        case Key::PERIOD:
            return shift ? '>' : '.';
        case Key::SLASH:
            return shift ? '?' : '/';

        default:
            return std::nullopt;
    }
}

inline bool TextTool::processEvent(const IInputPump::Event& event)
{
    if (const auto* key = std::get_if<IInputPump::EventKeyboard>(&event))
    {
        if (key->type() != IInputPump::EventKeyboard::Type::KEY_DOWN)
        {
            return false;
        }

        Shapes::TextShape* shape = activeShape();
        if (shape == nullptr)
        {
            return false;
        }

        using Key = IInputPump::EventKeyboard::Key;
        switch (key->key())
        {
            case Key::ESC:
                return finishEditing();

            case Key::BACKSPACE:
                eraseBeforeCaret();
                return true;

            case Key::DEL:
                eraseAtCaret();
                return true;

            case Key::LEFT:
                if (caret_pos_ > 0)
                {
                    --caret_pos_;
                }
                return true;

            case Key::RIGHT:
                if (caret_pos_ < shape->text().size())
                {
                    ++caret_pos_;
                }
                return true;

            case Key::HOME:
                caret_pos_ = 0;
                return true;

            case Key::END:
                caret_pos_ = shape->text().size();
                return true;

            default:
                if (const std::optional<char> symbol = keyToChar(*key); symbol.has_value())
                {
                    insertChar(*symbol);
                    return true;
                }
                return false;
        }
    }

    const auto* mouse = std::get_if<IInputPump::EventMouse>(&event);
    if (mouse == nullptr || mouse->type() != IInputPump::EventMouse::Type::LEFT_BUTTON_PRESSING)
    {
        return false;
    }

    const Vec2F global_pos = mouse->cursorPos();
    const Vec2F local_pos  = cameraToLocal(camera_, global_pos);

    if (const std::optional<TObject::ID> hit = document_.hitTest(global_pos); hit.has_value())
    {
        auto* clicked = dynamic_cast<Shapes::TextShape*>(ApplicationCore::instance().findObject(*hit));
        if (clicked != nullptr)
        {
            if (editing_shape_id_ != clicked->id())
            {
                finishEditing();
                editing_shape_id_ = clicked->id();
                created_          = false;
                dirty_            = false;
            }

            caret_pos_ = clicked->text().size();
            return true;
        }
    }

    if (activeShape() != nullptr)
    {
        finishEditing();
        return true;
    }

    auto shape = std::make_unique<Shapes::TextShape>("", font_id_);

    IRenderer::TextFormat format = shape->getFormat();
    format.font_size             = settings_.font_size;
    format.padding               = std::max(settings_.padding, 0.0F);
    shape->setFormat(format);

    const Vec2F initial_size = shape->scaling();
    shape->setTranslation(local_pos + initial_size * 0.5F);
    applyColor(*shape, palette_.color());

    IDocument::TShape* raw = shape.get();
    editing_shape_id_      = raw->id();
    created_               = true;
    dirty_                 = false;
    caret_pos_             = 0;

    document_.addShape(std::move(shape));
    return true;
}

inline void TextTool::render()
{
    Shapes::TextShape* shape = activeShape();
    if (shape == nullptr)
    {
        return;
    }

    const Matrix3F&              transform   = shape->transform();
    const IRenderer::TextFormat& format      = shape->getFormat();
    const float                  padding     = std::max(format.padding, 0.0F);
    const float                  width       = std::abs(shape->scaling().x());
    const float                  height      = std::abs(shape->scaling().y());
    const float                  safe_width  = std::max(width, 1.0F);
    const float                  safe_height = std::max(height, 1.0F);

    /* The renderer draws the text inset by the format padding, so the guide must
     * cover the text content area rather than the padded shape bounds. */
    const float inset_x = std::min(padding / safe_width, 0.5F);
    const float inset_y = std::min(padding / safe_height, 0.5F);
    const float left    = -0.5F + inset_x;
    const float right   = +0.5F - inset_x;
    const float top     = -0.5F + inset_y;
    const float bottom  = +0.5F - inset_y;

    const Vec2F corner_1 = cameraToGlobal(camera_, transform.transformPoint(Vec2F{left, top}));
    const Vec2F corner_2 = cameraToGlobal(camera_, transform.transformPoint(Vec2F{right, top}));
    const Vec2F corner_3 = cameraToGlobal(camera_, transform.transformPoint(Vec2F{right, bottom}));
    const Vec2F corner_4 = cameraToGlobal(camera_, transform.transformPoint(Vec2F{left, bottom}));

    const IRenderer::Color guide = IRenderer::Color::BLUE;
    renderer_.renderLine(guide, corner_1, corner_2);
    renderer_.renderLine(guide, corner_2, corner_3);
    renderer_.renderLine(guide, corner_3, corner_4);
    renderer_.renderLine(guide, corner_4, corner_1);

    const std::string& text   = shape->text();
    const std::size_t  caret  = std::min(caret_pos_, text.size());
    const int          font   = std::max(format.font_size, 1);
    const float        char_w = static_cast<float>(font) * settings_.char_width_factor;
    const float        line_h = static_cast<float>(font) * settings_.line_spacing;

    int         line_index = 0;
    std::size_t column     = 0;
    for (std::size_t index = 0; index < caret; ++index)
    {
        if (text[index] == '\n')
        {
            ++line_index;
            column = 0;
        }
        else
        {
            ++column;
        }
    }

    const float norm_x =
        std::clamp(-0.5F + (padding + static_cast<float>(column) * char_w) / safe_width, -0.49F, 0.49F);
    const float norm_y_1 = -0.5F + (padding + static_cast<float>(line_index) * line_h) / safe_height;
    const float norm_y_2 = -0.5F + (padding + static_cast<float>(line_index + 1) * line_h) / safe_height;

    const Vec2F caret_top    = cameraToGlobal(camera_, transform.transformPoint(Vec2F{norm_x, norm_y_1}));
    const Vec2F caret_bottom = cameraToGlobal(camera_, transform.transformPoint(Vec2F{norm_x, norm_y_2}));

    renderer_.renderLine(IRenderer::Color::WHITE, caret_top, caret_bottom);
}

}; // namespace Tools

}; // namespace Kabuto
