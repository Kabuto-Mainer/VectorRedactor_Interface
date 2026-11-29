#pragma once

#include "Interfaces/IID.hpp"
#include "Utils/BoxF.hpp"

constexpr static const IID IID_RENDERER_CLIP = 0x00'CF'E3'06'4F'49'8C'D1;

namespace Kabuto
{

/* Отдельный интерфейс обрезки (scissor) рендера.
 *
 * Выделен в самостоятельный интерфейс, чтобы не менять ABI базового
 * IRenderer: рендерер, который умеет клиппинг, дополнительно наследует
 * IRendererClip и регистрирует его под IID_RENDERER_CLIP.
 *
 * Клип работает как стек: pushClip устанавливает прямоугольник обрезки и
 * запоминает предыдущий, popClip восстанавливает его. */
class IRendererClip
{
public:
    IRendererClip()          = default;
    virtual ~IRendererClip() = default;

    IRendererClip(const IRendererClip&)            = delete;
    IRendererClip(IRendererClip&&)                 = delete;
    IRendererClip& operator=(const IRendererClip&) = delete;
    IRendererClip& operator=(IRendererClip&&)      = delete;

    virtual void pushClip(const BoxF& box) = 0;
    virtual void popClip()                 = 0;
}; // class IRendererClip

} // namespace Kabuto
