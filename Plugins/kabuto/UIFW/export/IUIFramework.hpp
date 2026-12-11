#pragma once

#include "Interfaces/IID.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Utils/ACommand.hpp"
#include "Utils/BoxF.hpp"
#include "Utils/TWidget.hpp"
#include "Utils/Vec2F.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace Kabuto
{

constexpr IID IID_IUIFramework = 0x00'06;

class IUIFramework
{
public:
    struct Action;

    struct ButtonDescription;
    struct SwitcherDescription;
    struct ContextMenuDescription;
    struct ButtonPoolDescription;
    struct SwitcherPoolDescription;
    struct WindowMenuDescription;

    struct LabelDescription;
    struct TextFieldDescription;
    struct TextAreaDescription;
    struct ScrollViewDescription;
    struct ScrollBarDescription;
    struct SliderDescription;
    struct CheckboxDescription;
    struct ProgressBarDescription;

    class Button;
    class Switcher;
    class ContextMenu;
    class ButtonPool;
    class SwitcherPool;
    class WindowMenu;

    class Label;
    class TextField;
    class TextArea;
    class ScrollView;
    class ScrollBar;
    class Slider;
    class Checkbox;
    class ProgressBar;

    enum class Direction;
    enum class Role;
    using EventHandler = std::function<bool(const IInputPump::Event&)>;
    using Icon         = std::variant<std::string, IRenderer::TextureID>;

    virtual ~IUIFramework() = default;

    virtual std::unique_ptr<Button>       create(ButtonDescription& description)       = 0;
    virtual std::unique_ptr<Switcher>     create(SwitcherDescription& description)     = 0;
    virtual std::unique_ptr<ContextMenu>  create(ContextMenuDescription& description)  = 0;
    virtual std::unique_ptr<ButtonPool>   create(ButtonPoolDescription& description)   = 0;
    virtual std::unique_ptr<SwitcherPool> create(SwitcherPoolDescription& description) = 0;
    virtual std::unique_ptr<WindowMenu>   create(WindowMenuDescription& description)   = 0;

    virtual std::unique_ptr<Label>       create(LabelDescription& description)       = 0;
    virtual std::unique_ptr<TextField>   create(TextFieldDescription& description)   = 0;
    virtual std::unique_ptr<TextArea>    create(TextAreaDescription& description)    = 0;
    virtual std::unique_ptr<ScrollView>  create(ScrollViewDescription& description)  = 0;
    virtual std::unique_ptr<ScrollBar>   create(ScrollBarDescription& description)   = 0;
    virtual std::unique_ptr<Slider>      create(SliderDescription& description)      = 0;
    virtual std::unique_ptr<Checkbox>    create(CheckboxDescription& description)    = 0;
    virtual std::unique_ptr<ProgressBar> create(ProgressBarDescription& description) = 0;

    virtual void registryTheme(const std::string& name, const IRenderer::Color& primary,
                               const IRenderer::Color& secondary, const IRenderer::Color& neutral,
                               const IRenderer::Color& accent, const IRenderer::Color& unical) = 0;
    virtual bool setTheme(const std::string& name)                                             = 0;
    virtual bool setFont(const std::string& path)                                              = 0;
}; // class IUIFramework

enum class IUIFramework::Direction
{
    VERTICAL,
    HORIZONTAL,
    MAX,
};

enum class IUIFramework::Role
{
    DEFAULT,
    PRIMARY,
    DANGER,
    MAX,
};

struct IUIFramework::Action
{
    std::vector<std::function<void(void)>> callbacks;
}; // struct Action

class IUIFramework::Button : public TWidget
{
}; // class Button

class IUIFramework::Switcher : public TWidget
{
public:
    virtual bool isActive() const       = 0;
    virtual void setActive(bool active) = 0;
    virtual void deactivate()           = 0;
}; // class Switcher

class IUIFramework::ContextMenu : public TWidget
{
public:
    virtual void add(std::unique_ptr<Button> button)     = 0;
    virtual void add(std::unique_ptr<Switcher> switcher) = 0;
}; // class ContextMenu

class IUIFramework::ButtonPool : public TWidget
{
public:
    virtual void add(std::unique_ptr<Button> button) = 0;
    virtual void setFixed(bool fixed)                = 0;
    virtual bool isFixed() const                     = 0;
}; // class ButtonPool

class IUIFramework::SwitcherPool : public TWidget
{
public:
    virtual void add(std::unique_ptr<Switcher> switcher) = 0;
    virtual void setFixed(bool fixed)                    = 0;
    virtual bool isFixed() const                         = 0;
}; // class SwitcherPool

class IUIFramework::WindowMenu : public TWidget
{
public:
    virtual void setLabel(const std::string& label)      = 0;
    virtual BoxF contentBox() const                      = 0;
    virtual void add(std::unique_ptr<TWidget> widget)    = 0;
    virtual void setFixed(bool fixed)                    = 0;
    virtual bool isFixed() const                         = 0;
    virtual void add(std::unique_ptr<Button> button)     = 0;
    virtual void add(std::unique_ptr<Switcher> switcher) = 0;
    virtual void add(std::unique_ptr<ContextMenu> menu)  = 0;
    virtual void add(std::unique_ptr<ButtonPool> pool)   = 0;
    virtual void add(std::unique_ptr<SwitcherPool> pool) = 0;
}; // class WindowMenu

class IUIFramework::Label : public TWidget
{
public:
    virtual void setText(const std::string& text) = 0;
}; // class Label

class IUIFramework::TextField : public TWidget
{
public:
    virtual const std::string& text() const                     = 0;
    virtual void               setText(const std::string& text) = 0;
    virtual void               setEnabled(bool enabled)         = 0;
    virtual bool               isEnabled() const                = 0;
}; // class TextField

class IUIFramework::TextArea : public TWidget
{
public:
    virtual const std::string& text() const                     = 0;
    virtual void               setText(const std::string& text) = 0;
    virtual void               setEnabled(bool enabled)         = 0;
    virtual bool               isEnabled() const                = 0;
}; // class TextArea

class IUIFramework::ScrollView : public TWidget
{
public:
    virtual void add(std::unique_ptr<TWidget> child) = 0;
}; // class ScrollView

class IUIFramework::ScrollBar : public TWidget
{
public:
    virtual float value() const                = 0;
    virtual void  setValue(float value)        = 0;
    virtual void  setVisibleRange(float range) = 0;
    virtual void  setEnabled(bool enabled)     = 0;
    virtual bool  isEnabled() const            = 0;
}; // class ScrollBar

class IUIFramework::Slider : public TWidget
{
public:
    virtual float value() const            = 0;
    virtual void  setValue(float value)    = 0;
    virtual void  setEnabled(bool enabled) = 0;
    virtual bool  isEnabled() const        = 0;
}; // class Slider

class IUIFramework::Checkbox : public TWidget
{
public:
    virtual bool checked() const          = 0;
    virtual void setChecked(bool checked) = 0;
    virtual void setEnabled(bool enabled) = 0;
    virtual bool isEnabled() const        = 0;
}; // class Checkbox

class IUIFramework::ProgressBar : public TWidget
{
public:
    virtual float value() const         = 0;
    virtual void  setValue(float value) = 0;
}; // class ProgressBar

struct IUIFramework::ButtonDescription
{
    BoxF                       box;
    std::optional<std::string> text;
    std::optional<Icon>        icon;
    Action                     on_press;
    Role                       role = Role::DEFAULT;
}; // struct ButtonDescription

struct IUIFramework::SwitcherDescription
{
    BoxF                            box;
    std::optional<std::string>      text;
    std::optional<Icon>             icon;
    std::optional<IRenderer::Color> fill;
    Action                          on_active;
    Action                          on_deactive;
    Role                            role = Role::DEFAULT;
}; // struct SwitcherDescription

struct IUIFramework::ContextMenuDescription
{
    Vec2F                       min_point;
    Direction                   direction = Direction::VERTICAL;
    std::optional<EventHandler> on_event;
    Role                        role = Role::DEFAULT;
}; // struct ContextMenuDescription

struct IUIFramework::ButtonPoolDescription
{
    Vec2F     min_point;
    Vec2F     size;
    Direction direction = Direction::VERTICAL;
    Role      role      = Role::DEFAULT;
    float     gap       = 4.0F;
    bool      fixed     = false;
}; // struct ButtonPoolDescription

struct IUIFramework::SwitcherPoolDescription
{
    Vec2F     min_point;
    Vec2F     size;
    Direction direction = Direction::VERTICAL;
    Role      role      = Role::DEFAULT;
    float     gap       = 4.0F;
    bool      fixed     = false;
}; // struct SwitcherPoolDescription

struct IUIFramework::WindowMenuDescription
{
    BoxF                        box;
    std::optional<EventHandler> on_event;
    std::optional<Action>       on_close;
    std::optional<std::string>  label;
    Role                        role  = Role::DEFAULT;
    bool                        fixed = false;
}; // struct WindowMenuDescription

struct IUIFramework::LabelDescription
{
    BoxF        box;
    std::string text;
    Role        role = Role::DEFAULT;
    bool        wrap = false;
}; // struct LabelDescription

struct IUIFramework::TextFieldDescription
{
    BoxF                                    box;
    std::string                             text;
    std::string                             placeholder;
    Role                                    role       = Role::DEFAULT;
    std::size_t                             max_length = 0; // 0 — без ограничения
    std::function<void(const std::string&)> on_change;
    std::function<void(const std::string&)> on_submit;
}; // struct TextFieldDescription

struct IUIFramework::TextAreaDescription
{
    BoxF                                    box;
    std::string                             text;
    std::string                             placeholder;
    Role                                    role = Role::DEFAULT;
    std::function<void(const std::string&)> on_change;
}; // struct TextAreaDescription

struct IUIFramework::ScrollViewDescription
{
    BoxF      box;
    Direction direction = Direction::VERTICAL;
    Role      role      = Role::DEFAULT;
}; // struct ScrollViewDescription

struct IUIFramework::ScrollBarDescription
{
    BoxF                       box;
    Direction                  direction     = Direction::VERTICAL;
    float                      value         = 0.0F;
    float                      visible_range = 1.0F;
    Role                       role          = Role::DEFAULT;
    std::function<void(float)> on_change;
}; // struct ScrollBarDescription

struct IUIFramework::SliderDescription
{
    BoxF                       box;
    float                      value = 0.0F;
    Role                       role  = Role::DEFAULT;
    std::function<void(float)> on_change;
}; // struct SliderDescription

struct IUIFramework::CheckboxDescription
{
    BoxF                      box;
    bool                      checked = false;
    std::string               label;
    Role                      role = Role::DEFAULT;
    std::function<void(bool)> on_toggle;
}; // struct CheckboxDescription

struct IUIFramework::ProgressBarDescription
{
    BoxF  box;
    float value = 0.0F;
    Role  role  = Role::DEFAULT;
}; // struct ProgressBarDescription

}; // namespace Kabuto
