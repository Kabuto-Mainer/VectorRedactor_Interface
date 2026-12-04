#pragma once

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

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <variant>
#include <vector>

namespace Kabuto
{

namespace Tools
{

/**
 * Selects, moves, rotates and resizes shapes. A click on empty canvas starts a
 * marquee selection; dragging an already selected shape or a handle transforms
 * the selection. Delete removes the selected shapes.
 *
 * All calculations are done in document coordinates. Multiple selected shapes
 * are transformed as a group with an axis-aligned common frame.
 */
class SelectTool final : public IToolManager::ATool
{
public:
    static constexpr IToolManager::ATool::ID ID = 5;

    SelectTool(IDocument& document, IHistory& history, ICamera& camera, IRenderer& renderer,
               SelectSettings settings = {});
    ~SelectTool() override = default;

    SelectTool(const SelectTool&)            = delete;
    SelectTool(SelectTool&&)                 = delete;
    SelectTool& operator=(const SelectTool&) = delete;
    SelectTool& operator=(SelectTool&&)      = delete;

    IToolManager::ATool::ID id() const override;
    bool                    processEvent(const IInputPump::Event& event) override;
    void                    enable() override;
    void                    disable() override;

    void render();

private:
    enum class Mode
    {
        NONE,
        MOVE,
        RESIZE,
        ROTATE,
        BOX_SELECT,
    };

    class ShapeCollector;

    struct InitialShapeState
    {
        Vec2F translation;
        Vec2F scaling;
        float rotation = 0.0F;
    }; // struct InitialShapeState

    Vec2F toLocal(const Vec2F& global_pos) const;
    Vec2F toGlobal(const Vec2F& local_pos) const;

    std::vector<IDocument::TShape*> selectedShapes() const;
    bool                            isSelected(TObject::ID shape_id) const;
    void                            clearSelection();
    void                            captureInitialStates(const std::vector<IDocument::TShape*>& shapes);

    std::optional<BoxF>  groupBounds(const std::vector<IDocument::TShape*>& shapes) const;
    std::array<Vec2F, 8> selectionHandles(const std::vector<IDocument::TShape*>& shapes) const;
    Vec2F                rotateHandlePos(const std::vector<IDocument::TShape*>& shapes) const;

    bool hitTestPoint(const Vec2F& point, const Vec2F& target, float radius) const;
    int  hitTestResizeHandle(const std::vector<IDocument::TShape*>& shapes, const Vec2F& local_pos) const;

    bool onMouseDown(const Vec2F& global_pos);
    bool onMouseMove(const Vec2F& global_pos);
    bool onMouseUp();
    bool onKeyDown(const IInputPump::EventKeyboard& key);

    void commitIfDirty();
    void resetInteraction();

    IDocument&     document_;
    IHistory&      history_;
    ICamera&       camera_;
    IRenderer&     renderer_;
    SelectSettings settings_;

    std::unordered_set<TObject::ID> selected_ids_;
    Mode                            mode_ = Mode::NONE;

    Vec2F box_select_start_;
    Vec2F box_select_current_;

    Vec2F                                              previous_mouse_local_;
    Vec2F                                              fixed_anchor_;
    Vec2F                                              group_center_;
    BoxF                                               initial_group_box_;
    float                                              group_visual_angle_ = 0.0F;
    int                                                active_handle_idx_  = -1;
    bool                                               dirty_              = false;
    std::unordered_map<TObject::ID, InitialShapeState> initial_states_;
}; // class SelectTool

class SelectTool::ShapeCollector final : public IDocument::Visitor
{
public:
    bool visit(IDocument::TShape& shape) override
    {
        static_cast<void>(shape);
        return true;
    }

    bool visit(const IDocument::TShape& shape) override
    {
        shapes_.push_back(&shape);
        return true;
    }

    const std::vector<const IDocument::TShape*>& shapes() const
    {
        return shapes_;
    }

private:
    std::vector<const IDocument::TShape*> shapes_;
}; // class SelectTool::ShapeCollector

/* ====================== Implementation ====================== */

inline SelectTool::SelectTool(IDocument& document, IHistory& history, ICamera& camera, IRenderer& renderer,
                              SelectSettings settings) :
    document_(document), history_(history), camera_(camera), renderer_(renderer), settings_(settings)
{
}

inline IToolManager::ATool::ID SelectTool::id() const
{
    return ID;
}

inline void SelectTool::enable()
{
}

inline void SelectTool::disable()
{
    commitIfDirty();
    resetInteraction();
    clearSelection();
}

inline Vec2F SelectTool::toLocal(const Vec2F& global_pos) const
{
    return cameraToLocal(camera_, global_pos);
}

inline Vec2F SelectTool::toGlobal(const Vec2F& local_pos) const
{
    return cameraToGlobal(camera_, local_pos);
}

inline std::vector<IDocument::TShape*> SelectTool::selectedShapes() const
{
    std::vector<IDocument::TShape*> result;
    result.reserve(selected_ids_.size());

    for (const TObject::ID shape_id : selected_ids_)
    {
        auto* shape = dynamic_cast<IDocument::TShape*>(ApplicationCore::instance().findObject(shape_id));
        if (shape != nullptr)
        {
            result.push_back(shape);
        }
    }

    return result;
}

inline bool SelectTool::isSelected(TObject::ID shape_id) const
{
    return selected_ids_.contains(shape_id);
}

inline void SelectTool::clearSelection()
{
    selected_ids_.clear();
    initial_states_.clear();
    mode_               = Mode::NONE;
    active_handle_idx_  = -1;
    group_visual_angle_ = 0.0F;
    dirty_              = false;
}

inline void SelectTool::captureInitialStates(const std::vector<IDocument::TShape*>& shapes)
{
    initial_states_.clear();
    for (const IDocument::TShape* shape : shapes)
    {
        initial_states_[shape->id()] = InitialShapeState{
            .translation = shape->translation(),
            .scaling     = shape->scaling(),
            .rotation    = shape->rotation(),
        };
    }
}

inline std::optional<BoxF> SelectTool::groupBounds(const std::vector<IDocument::TShape*>& shapes) const
{
    if (shapes.empty())
    {
        return std::nullopt;
    }

    const BoxF first = shapes.front()->axesAlignedBoundingBox();
    float      min_x = std::min(first.left(), first.right());
    float      min_y = std::min(first.top(), first.bottom());
    float      max_x = std::max(first.left(), first.right());
    float      max_y = std::max(first.top(), first.bottom());

    for (std::size_t index = 1; index < shapes.size(); ++index)
    {
        const BoxF bounds = shapes[index]->axesAlignedBoundingBox();
        min_x             = std::min({min_x, bounds.left(), bounds.right()});
        min_y             = std::min({min_y, bounds.top(), bounds.bottom()});
        max_x             = std::max({max_x, bounds.left(), bounds.right()});
        max_y             = std::max({max_y, bounds.top(), bounds.bottom()});
    }

    return BoxF(min_x, min_y, max_x, max_y);
}

inline std::array<Vec2F, 8> SelectTool::selectionHandles(const std::vector<IDocument::TShape*>& shapes) const
{
    if (shapes.size() == 1)
    {
        const Matrix3F& transform = shapes.front()->transform();
        return {
            transform.transformPoint(Vec2F{-0.5F, -0.5F}), transform.transformPoint(Vec2F{0.0F, -0.5F}),
            transform.transformPoint(Vec2F{+0.5F, -0.5F}), transform.transformPoint(Vec2F{+0.5F, 0.0F}),
            transform.transformPoint(Vec2F{+0.5F, +0.5F}), transform.transformPoint(Vec2F{0.0F, +0.5F}),
            transform.transformPoint(Vec2F{-0.5F, +0.5F}), transform.transformPoint(Vec2F{-0.5F, 0.0F}),
        };
    }

    const BoxF  box      = (mode_ == Mode::ROTATE) ? initial_group_box_ : groupBounds(shapes).value_or(BoxF{});
    const Vec2F center   = box.center();
    const Vec2F half     = box.size() * 0.5F;
    const float angle    = (mode_ == Mode::ROTATE) ? group_visual_angle_ : 0.0F;
    const auto  rotation = Matrix3F::rotation(angle);

    return {
        center + rotation.transformPoint(Vec2F{-half.x(), -half.y()}),
        center + rotation.transformPoint(Vec2F{0.0F, -half.y()}),
        center + rotation.transformPoint(Vec2F{+half.x(), -half.y()}),
        center + rotation.transformPoint(Vec2F{+half.x(), 0.0F}),
        center + rotation.transformPoint(Vec2F{+half.x(), +half.y()}),
        center + rotation.transformPoint(Vec2F{0.0F, +half.y()}),
        center + rotation.transformPoint(Vec2F{-half.x(), +half.y()}),
        center + rotation.transformPoint(Vec2F{-half.x(), 0.0F}),
    };
}

inline Vec2F SelectTool::rotateHandlePos(const std::vector<IDocument::TShape*>& shapes) const
{
    if (shapes.size() == 1)
    {
        const IDocument::TShape* shape  = shapes.front();
        const float              height = std::abs(shape->scaling().y());
        if (height <= 1e-4F)
        {
            return shape->translation();
        }

        const float normalized_offset = -0.5F - (settings_.rotate_handle_dist / height);
        return shape->transform().transformPoint(Vec2F{0.0F, normalized_offset});
    }

    const BoxF  box    = (mode_ == Mode::ROTATE) ? initial_group_box_ : groupBounds(shapes).value_or(BoxF{});
    const Vec2F center = box.center();
    const Vec2F half   = box.size() * 0.5F;
    const float angle  = (mode_ == Mode::ROTATE) ? group_visual_angle_ : 0.0F;

    return center + Matrix3F::rotation(angle).transformPoint(Vec2F{0.0F, -half.y() - settings_.rotate_handle_dist});
}

inline bool SelectTool::hitTestPoint(const Vec2F& point, const Vec2F& target, float radius) const
{
    return std::abs(point.x() - target.x()) <= radius && std::abs(point.y() - target.y()) <= radius;
}

inline int SelectTool::hitTestResizeHandle(const std::vector<IDocument::TShape*>& shapes, const Vec2F& local_pos) const
{
    const std::array<Vec2F, 8> handles = selectionHandles(shapes);
    for (int index = 0; index < 8; ++index)
    {
        if (hitTestPoint(local_pos, handles[index], settings_.handle_half_size + 3.0F))
        {
            return index;
        }
    }

    return -1;
}

inline bool SelectTool::processEvent(const IInputPump::Event& event)
{
    if (const auto* key = std::get_if<IInputPump::EventKeyboard>(&event))
    {
        if (key->type() == IInputPump::EventKeyboard::Type::KEY_DOWN)
        {
            return onKeyDown(*key);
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
            return onMouseDown(mouse->cursorPos());

        case MOTION:
            return onMouseMove(mouse->cursorPos());

        case LEFT_BUTTON_RELEASING:
            return onMouseUp();

        default:
            return false;
    }
}

inline void SelectTool::commitIfDirty()
{
    if (!dirty_)
    {
        return;
    }

    history_.commit();
    dirty_ = false;
}

inline void SelectTool::resetInteraction()
{
    mode_               = Mode::NONE;
    active_handle_idx_  = -1;
    group_visual_angle_ = 0.0F;
    initial_states_.clear();
    dirty_ = false;
}

inline bool SelectTool::onKeyDown(const IInputPump::EventKeyboard& key)
{
    using Key = IInputPump::EventKeyboard::Key;

    if (key.key() == Key::ESC)
    {
        if (mode_ != Mode::NONE && mode_ != Mode::BOX_SELECT)
        {
            commitIfDirty();
            resetInteraction();
            return true;
        }

        if (!selected_ids_.empty())
        {
            clearSelection();
            return true;
        }

        return false;
    }

    if (key.key() == Key::DEL || key.key() == Key::BACKSPACE)
    {
        if (!selected_ids_.empty())
        {
            for (const TObject::ID shape_id : selected_ids_)
            {
                document_.removeShape(shape_id);
            }

            clearSelection();
            history_.commit();
            return true;
        }
    }

    return false;
}

inline bool SelectTool::onMouseDown(const Vec2F& global_pos)
{
    const Vec2F local_pos = toLocal(global_pos);
    const auto  shapes    = selectedShapes();

    if (!shapes.empty())
    {
        if (hitTestPoint(local_pos, rotateHandlePos(shapes), settings_.handle_half_size + 4.0F))
        {
            previous_mouse_local_ = local_pos;
            group_visual_angle_   = 0.0F;
            captureInitialStates(shapes);

            if (shapes.size() == 1)
            {
                group_center_ = shapes.front()->translation();
            }
            else
            {
                initial_group_box_ = groupBounds(shapes).value_or(BoxF{});
                group_center_      = initial_group_box_.center();
            }

            dirty_ = false;
            mode_  = Mode::ROTATE;
            return true;
        }

        const int handle_index = hitTestResizeHandle(shapes, local_pos);
        if (handle_index != -1)
        {
            const std::array<Vec2F, 8> handles = selectionHandles(shapes);
            active_handle_idx_                 = handle_index;
            fixed_anchor_                      = handles[(handle_index + 4) % 8];

            captureInitialStates(shapes);
            if (shapes.size() > 1)
            {
                initial_group_box_ = groupBounds(shapes).value_or(BoxF{});
            }

            dirty_ = false;
            mode_  = Mode::RESIZE;
            return true;
        }
    }

    if (shapes.size() > 1)
    {
        if (const std::optional<BoxF> bounds = groupBounds(shapes); bounds.has_value())
        {
            const float min_x = std::min(bounds->left(), bounds->right());
            const float max_x = std::max(bounds->left(), bounds->right());
            const float min_y = std::min(bounds->top(), bounds->bottom());
            const float max_y = std::max(bounds->top(), bounds->bottom());

            if (local_pos.x() >= min_x && local_pos.x() <= max_x && local_pos.y() >= min_y && local_pos.y() <= max_y)
            {
                previous_mouse_local_ = local_pos;
                dirty_                = false;
                mode_                 = Mode::MOVE;
                return true;
            }
        }
    }

    if (const std::optional<TObject::ID> hit = document_.hitTest(global_pos); hit.has_value())
    {
        if (!isSelected(*hit))
        {
            selected_ids_.clear();
            selected_ids_.insert(*hit);
        }

        previous_mouse_local_ = local_pos;
        dirty_                = false;
        mode_                 = selected_ids_.empty() ? Mode::NONE : Mode::MOVE;
        return true;
    }

    clearSelection();
    box_select_start_   = local_pos;
    box_select_current_ = local_pos;
    mode_               = Mode::BOX_SELECT;
    return true;
}

inline bool SelectTool::onMouseMove(const Vec2F& global_pos)
{
    if (mode_ == Mode::NONE)
    {
        return false;
    }

    const Vec2F local_pos = toLocal(global_pos);
    if (mode_ == Mode::BOX_SELECT)
    {
        box_select_current_ = local_pos;
        return true;
    }

    const auto shapes = selectedShapes();
    if (shapes.empty())
    {
        clearSelection();
        return false;
    }

    if (mode_ == Mode::MOVE)
    {
        const Vec2F delta = local_pos - previous_mouse_local_;
        for (IDocument::TShape* shape : shapes)
        {
            shape->translate(delta);
        }

        previous_mouse_local_ = local_pos;
        dirty_                = true;
        return true;
    }

    if (mode_ == Mode::ROTATE)
    {
        const Vec2F start_vector   = previous_mouse_local_ - group_center_;
        const Vec2F current_vector = local_pos - group_center_;

        if (start_vector.len() > 1e-3F && current_vector.len() > 1e-3F)
        {
            const float delta_angle =
                std::atan2(current_vector.y(), current_vector.x()) - std::atan2(start_vector.y(), start_vector.x());
            group_visual_angle_ = delta_angle;

            const Matrix3F rotation = Matrix3F::rotation(delta_angle);
            for (IDocument::TShape* shape : shapes)
            {
                const auto state = initial_states_.find(shape->id());
                if (state == initial_states_.end())
                {
                    continue;
                }

                const InitialShapeState& initial    = state->second;
                const Vec2F              relative   = initial.translation - group_center_;
                const Vec2F              new_center = group_center_ + rotation.transformPoint(relative);

                shape->setTranslation(new_center);
                shape->setRotation(initial.rotation + delta_angle);
            }

            dirty_ = true;
        }

        return true;
    }

    if (mode_ == Mode::RESIZE)
    {
        const bool resize_x = (active_handle_idx_ % 2 == 0) || (active_handle_idx_ == 3) || (active_handle_idx_ == 7);
        const bool resize_y = (active_handle_idx_ % 2 == 0) || (active_handle_idx_ == 1) || (active_handle_idx_ == 5);

        const float direction_x =
            (active_handle_idx_ == 2 || active_handle_idx_ == 3 || active_handle_idx_ == 4) ? 1.0F : -1.0F;
        const float direction_y =
            (active_handle_idx_ == 4 || active_handle_idx_ == 5 || active_handle_idx_ == 6) ? 1.0F : -1.0F;

        if (shapes.size() == 1)
        {
            IDocument::TShape* shape = shapes.front();
            const auto         state = initial_states_.find(shape->id());
            if (state == initial_states_.end())
            {
                return true;
            }

            const InitialShapeState& initial = state->second;
            const Vec2F diagonal   = Matrix3F::rotation(-initial.rotation).transformPoint(local_pos - fixed_anchor_);
            float       new_width  = initial.scaling.x();
            float       new_height = initial.scaling.y();
            float       offset_x   = 0.0F;
            float       offset_y   = 0.0F;

            if (resize_x)
            {
                new_width = std::max(diagonal.x() * direction_x, settings_.min_shape_size);
                offset_x  = direction_x * new_width * 0.5F;
            }

            if (resize_y)
            {
                new_height = std::max(diagonal.y() * direction_y, settings_.min_shape_size);
                offset_y   = direction_y * new_height * 0.5F;
            }

            const Vec2F new_center =
                fixed_anchor_ + Matrix3F::rotation(initial.rotation).transformPoint(Vec2F{offset_x, offset_y});

            shape->setScaling(Vec2F{new_width, new_height});
            shape->setTranslation(new_center);
            dirty_ = true;
            return true;
        }

        const float old_width  = std::abs(initial_group_box_.size().x());
        const float old_height = std::abs(initial_group_box_.size().y());
        const Vec2F diagonal   = local_pos - fixed_anchor_;

        float scale_x = 1.0F;
        float scale_y = 1.0F;

        if (resize_x && old_width > 1e-3F)
        {
            const float new_width = std::max(diagonal.x() * direction_x, settings_.min_shape_size);
            scale_x               = new_width / old_width;
        }

        if (resize_y && old_height > 1e-3F)
        {
            const float new_height = std::max(diagonal.y() * direction_y, settings_.min_shape_size);
            scale_y                = new_height / old_height;
        }

        for (IDocument::TShape* shape : shapes)
        {
            const auto state = initial_states_.find(shape->id());
            if (state == initial_states_.end())
            {
                continue;
            }

            const InitialShapeState& initial  = state->second;
            const Vec2F              relative = initial.translation - fixed_anchor_;

            const float cosine  = std::cos(initial.rotation);
            const float sine    = std::sin(initial.rotation);
            const float local_x = std::hypot(scale_x * cosine, scale_y * sine);
            const float local_y = std::hypot(-scale_x * sine, scale_y * cosine);

            shape->setTranslation(Vec2F{fixed_anchor_.x() + relative.x() * scale_x,
                                        fixed_anchor_.y() + relative.y() * scale_y});
            shape->setScaling(Vec2F{std::max(initial.scaling.x() * local_x, settings_.min_shape_size),
                                    std::max(initial.scaling.y() * local_y, settings_.min_shape_size)});
        }

        dirty_ = true;
        return true;
    }

    return false;
}

inline bool SelectTool::onMouseUp()
{
    if (mode_ == Mode::NONE)
    {
        return false;
    }

    if (mode_ == Mode::BOX_SELECT)
    {
        const float min_x = std::min(box_select_start_.x(), box_select_current_.x());
        const float min_y = std::min(box_select_start_.y(), box_select_current_.y());
        const float max_x = std::max(box_select_start_.x(), box_select_current_.x());
        const float max_y = std::max(box_select_start_.y(), box_select_current_.y());

        if ((max_x - min_x) > settings_.min_marquee_size || (max_y - min_y) > settings_.min_marquee_size)
        {
            ShapeCollector collector;
            document_.accept(collector);

            for (const IDocument::TShape* shape : collector.shapes())
            {
                const BoxF  bounds = shape->axesAlignedBoundingBox();
                const float left   = std::min(bounds.left(), bounds.right());
                const float right  = std::max(bounds.left(), bounds.right());
                const float top    = std::min(bounds.top(), bounds.bottom());
                const float bottom = std::max(bounds.top(), bounds.bottom());

                const bool overlaps = (left <= max_x) && (right >= min_x) && (top <= max_y) && (bottom >= min_y);
                if (overlaps)
                {
                    selected_ids_.insert(shape->id());
                }
            }
        }
    }

    commitIfDirty();
    resetInteraction();

    return true;
}

inline void SelectTool::render()
{
    const IRenderer::Color accent = IRenderer::Color::BLUE;
    const IRenderer::Color fill   = IRenderer::Color::WHITE;

    if (mode_ == Mode::BOX_SELECT)
    {
        const Vec2F first  = toGlobal(box_select_start_);
        const Vec2F second = toGlobal(box_select_current_);

        const Vec2F top_left{std::min(first.x(), second.x()), std::min(first.y(), second.y())};
        const Vec2F top_right{std::max(first.x(), second.x()), std::min(first.y(), second.y())};
        const Vec2F bottom_right{std::max(first.x(), second.x()), std::max(first.y(), second.y())};
        const Vec2F bottom_left{std::min(first.x(), second.x()), std::max(first.y(), second.y())};

        renderer_.renderLine(accent, top_left, top_right);
        renderer_.renderLine(accent, top_right, bottom_right);
        renderer_.renderLine(accent, bottom_right, bottom_left);
        renderer_.renderLine(accent, bottom_left, top_left);
    }

    const auto shapes = selectedShapes();
    if (shapes.empty())
    {
        return;
    }

    const std::array<Vec2F, 8> handles = selectionHandles(shapes);
    const Vec2F                top_mid = toGlobal(handles[1]);
    const Vec2F                rotate  = toGlobal(rotateHandlePos(shapes));

    for (int index = 0; index < 4; ++index)
    {
        const Vec2F first  = toGlobal(handles[index * 2]);
        const Vec2F second = toGlobal(handles[((index + 1) % 4) * 2]);
        renderer_.renderLine(accent, first, second);
    }

    renderer_.renderLine(accent, top_mid, rotate);

    const BoxF rotate_box{rotate.x() - settings_.handle_half_size, rotate.y() - settings_.handle_half_size,
                          rotate.x() + settings_.handle_half_size, rotate.y() + settings_.handle_half_size};
    renderer_.renderEllipse(fill, rotate_box);
    renderer_.renderEllipseLines(accent, rotate_box);

    for (const Vec2F& handle : handles)
    {
        const Vec2F global = toGlobal(handle);
        const BoxF  box{global.x() - settings_.handle_half_size, global.y() - settings_.handle_half_size,
                        global.x() + settings_.handle_half_size, global.y() + settings_.handle_half_size};
        renderer_.renderRect(fill, box);
        renderer_.renderRectLines(accent, box);
    }
}

}; // namespace Tools

}; // namespace Kabuto
