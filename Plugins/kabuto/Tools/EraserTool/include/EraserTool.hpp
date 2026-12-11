#pragma once

#include "Interfaces/IDocument.hpp"
#include "Interfaces/IInputPump.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/IToolManager.hpp"
#include "ToolsConfig.hpp"
#include "Utils/BoxF.hpp"
#include "Utils/TObject.hpp"
#include "Utils/Vec2F.hpp"
#include "export/IHistory.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <unordered_set>
#include <variant>

namespace Kabuto
{

namespace Tools
{

/**
 * Removes shapes under a circular brush. The brush follows the cursor, the
 * wheel changes its radius, and a whole stroke is committed to the history on
 * release.
 */
class EraserTool final : public IToolManager::ATool
{
public:
    static constexpr IToolManager::ATool::ID ID = 8;

    EraserTool(IDocument& document, IHistory& history, IRenderer& renderer, EraserSettings settings = {});
    ~EraserTool() override = default;

    EraserTool(const EraserTool&)            = delete;
    EraserTool(EraserTool&&)                 = delete;
    EraserTool& operator=(const EraserTool&) = delete;
    EraserTool& operator=(EraserTool&&)      = delete;

    IToolManager::ATool::ID id() const override;
    bool                    processEvent(const IInputPump::Event& event) override;
    void                    enable() override;
    void                    disable() override;

    void render();

private:
    void eraseAt(const Vec2F& global_pos);
    void eraseAlongSegment(const Vec2F& from_global, const Vec2F& to_global);
    void finishStroke();

    IDocument&     document_;
    IHistory&      history_;
    IRenderer&     renderer_;
    EraserSettings settings_;

    float radius_     = 14.0F;
    bool  erasing_    = false;
    bool  changed_    = false;
    bool  has_cursor_ = false;
    Vec2F cursor_global_;
    Vec2F previous_erase_global_;
}; // class EraserTool

/* ====================== Implementation ====================== */

inline EraserTool::EraserTool(IDocument& document, IHistory& history, IRenderer& renderer, EraserSettings settings) :
    document_(document), history_(history), renderer_(renderer), settings_(settings)
{
    settings_.min_radius = std::max(settings_.min_radius, 0.1F);
    settings_.max_radius = std::max(settings_.max_radius, settings_.min_radius);
    radius_              = std::clamp(settings_.default_radius, settings_.min_radius, settings_.max_radius);
}

inline IToolManager::ATool::ID EraserTool::id() const
{
    return ID;
}

inline void EraserTool::enable()
{
}

inline void EraserTool::disable()
{
    finishStroke();
    has_cursor_ = false;
}

inline void EraserTool::finishStroke()
{
    if (erasing_)
    {
        erasing_ = false;
    }

    if (changed_)
    {
        history_.commit();
        changed_ = false;
    }
}

inline void EraserTool::eraseAt(const Vec2F& global_pos)
{
    std::unordered_set<TObject::ID> to_remove;

    if (const std::optional<TObject::ID> hit = document_.hitTest(global_pos); hit.has_value())
    {
        to_remove.insert(*hit);
    }

    constexpr int                  SAMPLE_DIRECTIONS = 12;
    constexpr std::array<float, 2> RING_SCALES       = {0.5F, 1.0F};

    for (const float ring_scale : RING_SCALES)
    {
        const float radius = radius_ * ring_scale;
        for (int index = 0; index < SAMPLE_DIRECTIONS; ++index)
        {
            const float angle =
                (2.0F * std::numbers::pi_v<float> * static_cast<float>(index)) / static_cast<float>(SAMPLE_DIRECTIONS);
            const Vec2F sample{global_pos.x() + std::cos(angle) * radius, global_pos.y() + std::sin(angle) * radius};

            if (const std::optional<TObject::ID> hit = document_.hitTest(sample); hit.has_value())
            {
                to_remove.insert(*hit);
            }
        }
    }

    for (const TObject::ID shape_id : to_remove)
    {
        document_.removeShape(shape_id);
        changed_ = true;
    }
}

inline void EraserTool::eraseAlongSegment(const Vec2F& from_global, const Vec2F& to_global)
{
    const Vec2F difference = to_global - from_global;
    const float distance   = difference.len();
    const float step       = std::max(radius_ * 0.4F, 2.0F);

    if (distance <= step)
    {
        eraseAt(to_global);
        return;
    }

    const int steps = static_cast<int>(std::ceil(distance / step));
    for (int index = 1; index <= steps; ++index)
    {
        const float t = static_cast<float>(index) / static_cast<float>(steps);
        eraseAt(from_global + difference * t);
    }
}

inline bool EraserTool::processEvent(const IInputPump::Event& event)
{
    const auto* mouse = std::get_if<IInputPump::EventMouse>(&event);
    if (mouse == nullptr)
    {
        return false;
    }

    cursor_global_ = mouse->cursorPos();
    has_cursor_    = true;

    using enum IInputPump::EventMouse::Type;

    switch (mouse->type())
    {
        case LEFT_BUTTON_PRESSING:
            erasing_               = true;
            changed_               = false;
            previous_erase_global_ = cursor_global_;
            eraseAt(cursor_global_);
            return true;

        case MOTION:
            if (!erasing_)
            {
                return false;
            }

            eraseAlongSegment(previous_erase_global_, cursor_global_);
            previous_erase_global_ = cursor_global_;
            return true;

        case LEFT_BUTTON_RELEASING:
            if (!erasing_)
            {
                return false;
            }

            finishStroke();
            return true;

        case WHEEL_FORWARD:
            radius_ = std::min(radius_ + settings_.radius_step, settings_.max_radius);
            return true;

        case WHEEL_BACKWARD:
            radius_ = std::max(radius_ - settings_.radius_step, settings_.min_radius);
            return true;

        default:
            return false;
    }
}

inline void EraserTool::render()
{
    if (!has_cursor_)
    {
        return;
    }

    const BoxF ring_box{cursor_global_.x() - radius_, cursor_global_.y() - radius_, cursor_global_.x() + radius_,
                        cursor_global_.y() + radius_};
    const IRenderer::Color ring_color = erasing_ ? IRenderer::Color::RED : IRenderer::Color::WHITE;

    renderer_.renderEllipseLines(ring_color, ring_box);
}

}; // namespace Tools

}; // namespace Kabuto
