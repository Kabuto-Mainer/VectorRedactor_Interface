#pragma once

#include "Interfaces/IDocument.hpp"
#include "Interfaces/IInputPump.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/IToolManager.hpp"
#include "ToolGeometry.hpp"
#include "ToolsConfig.hpp"
#include "Utils/BoxF.hpp"
#include "Utils/Vec2F.hpp"
#include "export/ICamera.hpp"
#include "export/IHistory.hpp"
#include "export/ITextureInfo.hpp"
#include "export/ImageShape.hpp"
#include "kabuto/FileDialog/export/IFileDialog.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <variant>

namespace Kabuto
{

namespace Tools
{

/**
 * Places an image on the canvas.
 *
 * The source file is chosen through IFileDialog when the tool is activated.
 * The user then drags a frame and the image is fitted into it without changing
 * its aspect ratio. The shape stores the file path, so history snapshots and
 * saved documents can restore the picture.
 */
class ImageTool final : public IToolManager::ATool
{
public:
    static constexpr IToolManager::ATool::ID ID = 13;

    ImageTool(IDocument& document, IHistory& history, ICamera& camera, IRenderer& renderer, IFileDialog& file_dialog,
              ITextureInfo* texture_info, ImageSettings settings = {});
    ~ImageTool() override = default;

    ImageTool(const ImageTool&)            = delete;
    ImageTool(ImageTool&&)                 = delete;
    ImageTool& operator=(const ImageTool&) = delete;
    ImageTool& operator=(ImageTool&&)      = delete;

    IToolManager::ATool::ID id() const override;
    bool                    processEvent(const IInputPump::Event& event) override;
    void                    enable() override;
    void                    disable() override;

    void render();

private:
    bool chooseImage();

    bool beginDrag(const Vec2F& global_pos);
    bool updateDrag(const Vec2F& global_pos);
    bool endDrag(const Vec2F& global_pos);
    void cancel();

    Vec2F fittedSize(const Vec2F& box_size) const;

    IDocument&    document_;
    IHistory&     history_;
    ICamera&      camera_;
    IRenderer&    renderer_;
    IFileDialog&  file_dialog_;
    ITextureInfo* texture_info_ = nullptr;
    ImageSettings settings_;

    std::string          path_;
    IRenderer::TextureID texture_ = 0;
    Vec2F                native_size_{};
    bool                 aspect_known_ = false;

    bool  dragging_ = false;
    Vec2F start_local_;
    Vec2F current_local_;
}; // class ImageTool

/* ====================== Implementation ====================== */

inline ImageTool::ImageTool(IDocument& document, IHistory& history, ICamera& camera, IRenderer& renderer,
                            IFileDialog& file_dialog, ITextureInfo* texture_info, ImageSettings settings) :
    document_(document), history_(history), camera_(camera), renderer_(renderer), file_dialog_(file_dialog),
    texture_info_(texture_info), settings_(settings)
{
}

inline IToolManager::ATool::ID ImageTool::id() const
{
    return ID;
}

inline void ImageTool::enable()
{
    cancel();
    texture_ = 0;
    path_.clear();
    native_size_  = Vec2F{};
    aspect_known_ = false;

    chooseImage();
}

inline void ImageTool::disable()
{
    cancel();
}

inline bool ImageTool::chooseImage()
{
    IFileDialog::Request request;
    request.title = "Добавить изображение";
    request.filters.push_back(IFileDialog::Filter{"Изображения", "png,jpg,jpeg,bmp,gif,webp"});

    const std::optional<std::string> selected = file_dialog_.open(request);
    if (!selected || selected->empty())
    {
        return false;
    }

    const std::optional<IRenderer::TextureID> texture = renderer_.loadTexture(*selected);
    if (!texture)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "ImageTool can't load image '%s'", selected->c_str());
        return false;
    }

    path_         = *selected;
    texture_      = *texture;
    native_size_  = Vec2F{};
    aspect_known_ = false;

    if (texture_info_ != nullptr)
    {
        if (const std::optional<Vec2F> size = texture_info_->textureSize(texture_);
            size.has_value() && size->x() > 0.0F && size->y() > 0.0F)
        {
            native_size_  = *size;
            aspect_known_ = true;
        }
    }

    if (!aspect_known_)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING,
                             "ImageTool can't query the image size; the image can be stretched freely");
    }

    return true;
}

inline Vec2F ImageTool::fittedSize(const Vec2F& box_size) const
{
    if (!aspect_known_ || native_size_.x() <= 0.0F || native_size_.y() <= 0.0F)
    {
        return box_size;
    }

    const float scale = std::min(box_size.x() / native_size_.x(), box_size.y() / native_size_.y());
    if (!std::isfinite(scale) || scale <= 0.0F)
    {
        return Vec2F{};
    }

    return native_size_ * scale;
}

inline bool ImageTool::beginDrag(const Vec2F& global_pos)
{
    dragging_      = true;
    start_local_   = cameraToLocal(camera_, global_pos);
    current_local_ = start_local_;

    return true;
}

inline bool ImageTool::updateDrag(const Vec2F& global_pos)
{
    if (!dragging_)
    {
        return false;
    }

    current_local_ = cameraToLocal(camera_, global_pos);
    return true;
}

inline bool ImageTool::endDrag(const Vec2F& global_pos)
{
    if (!dragging_)
    {
        return false;
    }

    updateDrag(global_pos);
    dragging_ = false;

    const Vec2F global_start = cameraToGlobal(camera_, start_local_);
    const Vec2F global_end   = cameraToGlobal(camera_, current_local_);
    const Vec2F screen_size{std::abs(global_end.x() - global_start.x()), std::abs(global_end.y() - global_start.y())};

    if (screen_size.x() < settings_.min_drag_size || screen_size.y() < settings_.min_drag_size)
    {
        return true;
    }

    const Vec2F min{std::min(start_local_.x(), current_local_.x()), std::min(start_local_.y(), current_local_.y())};
    const Vec2F max{std::max(start_local_.x(), current_local_.x()), std::max(start_local_.y(), current_local_.y())};
    const Vec2F box_size = max - min;
    const Vec2F size     = fittedSize(box_size);
    const Vec2F center   = (min + max) * 0.5F;

    if (size.x() <= 0.0F || size.y() <= 0.0F)
    {
        return true;
    }

    auto shape = std::make_unique<Shapes::ImageShape>(path_);
    shape->setScaling(size);
    shape->setTranslation(center);
    document_.addShape(std::move(shape));

    history_.commit();
    return true;
}

inline void ImageTool::cancel()
{
    dragging_ = false;
}

inline bool ImageTool::processEvent(const IInputPump::Event& event)
{
    if (const auto* key = std::get_if<IInputPump::EventKeyboard>(&event))
    {
        if (key->type() == IInputPump::EventKeyboard::Type::KEY_DOWN &&
            key->key() == IInputPump::EventKeyboard::Key::ESC)
        {
            if (dragging_)
            {
                cancel();
                return true;
            }

            if (texture_ != 0)
            {
                texture_ = 0;
                path_.clear();
                native_size_  = Vec2F{};
                aspect_known_ = false;
                return true;
            }
        }

        return false;
    }

    const auto* mouse = std::get_if<IInputPump::EventMouse>(&event);
    if (mouse == nullptr)
    {
        return false;
    }

    using enum IInputPump::EventMouse::Type;

    switch (mouse->type())
    {
        case LEFT_BUTTON_PRESSING:
            if (texture_ == 0 && !chooseImage())
            {
                return true;
            }
            return beginDrag(mouse->cursorPos());

        case MOTION:
            return updateDrag(mouse->cursorPos());

        case LEFT_BUTTON_RELEASING:
            return endDrag(mouse->cursorPos());

        default:
            return false;
    }
}

inline void ImageTool::render()
{
    if (!dragging_ || texture_ == 0)
    {
        return;
    }

    const Vec2F first  = cameraToGlobal(camera_, start_local_);
    const Vec2F second = cameraToGlobal(camera_, current_local_);
    const BoxF  box{std::min(first.x(), second.x()), std::min(first.y(), second.y()), std::max(first.x(), second.x()),
                    std::max(first.y(), second.y())};

    const Vec2F box_size = box.size();
    const Vec2F size     = fittedSize(box_size);

    if (size.x() <= 0.0F || size.y() <= 0.0F)
    {
        return;
    }

    BoxF preview{size};
    preview.setCenter(box.center());

    renderer_.renderTexture(texture_, preview);
    renderer_.renderRectLines(IRenderer::Color::BLUE, preview);
}

}; // namespace Tools

}; // namespace Kabuto
