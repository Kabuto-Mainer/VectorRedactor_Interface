#pragma once

#include "Interfaces/IInputPump.hpp"
#include "Interfaces/IRenderer.hpp"
#include "StatusBar/IStatusBar.hpp"
#include "Utils/BoxF.hpp"
#include "Utils/Signal.hpp"
#include "Utils/TWidget.hpp"
#include "Utils/Vec2F.hpp"

#include <functional>
#include <string>

namespace MartAlx::UIFW
{

class Icon
{
public:
    explicit Icon(IRenderer::TextureID texture);
    explicit Icon(const std::string& filename);

    IRenderer::TextureID texture() const;
    void                 render(const BoxF& box) const;

private:
    IRenderer::TextureID texture_;
};

class Text
{
public:
    Text();
    explicit Text(const std::string& str, const IRenderer::Color& color = IRenderer::Color::BLACK);

    static Text empty();

    void setStr(const std::string& str);
    void clear();

    void render(const BoxF& box) const;

private:
    IRenderer::FontID font_;
    std::string       str_;
    IRenderer::Color  color_;
};

class BlankWindow : public TWidget
{
public:
    explicit BlankWindow(const BoxF& box, const IRenderer::Color& background = IRenderer::Color::LIGHT_GRAY);

    void setBackground(const IRenderer::Color& background);

    bool processEvent(const IInputPump::Event& event) override;
    void render() override;

private:
    IRenderer::Color background_;
};

class FramedWindow : public BlankWindow
{
public:
    explicit FramedWindow(const BoxF& box, const IRenderer::Color& background = IRenderer::Color::LIGHT_GRAY);

    void render() override;
};

class TextWindow : public BlankWindow
{
public:
    explicit TextWindow(const BoxF& box, const IRenderer::Color& color = IRenderer::Color::TRANSPARENT);

    void setText(const Text& text);
    void clear();

    void render() override;

private:
    Text text_;
};

class StandardWindow : public FramedWindow
{
public:
    explicit StandardWindow(const BoxF& box, const std::string& caption = "",
                            const IRenderer::Color& background = IRenderer::Color::LIGHT_GRAY);

    void connectAtClosing(std::function<void()> callback);

    bool processEvent(const IInputPump::Event& event) override;

private:
    void close() const;
    Signal<> at_closing_;
};

class ColorPreviewWindow : public FramedWindow
{
public:
    explicit ColorPreviewWindow(const BoxF& box);

    void render() override;
};

class StatusBar : public FramedWindow
{
public:
    StatusBar();

    void print(IStatusBar::Status status, const Text& caption);
    void clear();

    void render() override final;

protected:
    inline static const auto WIDGET_SIZE = BoxF(0.0F, 1030.0F, 1920.0F, 1080.0F);

private:
    Text               caption_ = Text::empty();
    IStatusBar::Status status_  = IStatusBar::Status::INFO;
};

class AButton : public TWidget
{
public:
    enum class State
    {
        NORMAL,
        HOVERED,
        PRESSED,
	DRAGGING,
    };

    [[deprecated]] AButton() = default;
    explicit AButton(const BoxF& box);

    State state() const;
    void  connectOnPress(std::function<void()> callback);
    void  connectOnHover(std::function<void()> callback);
    /* NOTE: callback takes delta mouse position */
    void connectOnDrag(std::function<void(const Vec2F&)> callback);

    void render() override = 0;
    bool processEvent(const IInputPump::Event& event) override;

private:
    State    state_ = State::NORMAL;

    Signal<> on_press_;
    Signal<> on_hover_;
    Signal<const Vec2F &> on_drag_;

    Vec2F old_cursor_pos_;
};

class TexturedButton : public AButton
{
public:
    struct Icons
    {
        Icon normal, hovered, pressed;
    };

    explicit TexturedButton(const Icons& icons);
    TexturedButton(const BoxF& box, const Icons& icons);

    void render() override final;

private:
    Icons icons_;
};

class StandardButton : public AButton
{
public:
    explicit StandardButton(const Icon& icon);
    StandardButton(const BoxF& box, const Icon& icon);

    void render() override;

private:
    Icon icon_;
};

/* NOTE:
 * ToggleButton is a button that can have another, toggle state
 * that does mean that the button is selected now.
 */
class ToggleButton : public StandardButton
{
public:
    explicit ToggleButton(const Icon& icon);
    ToggleButton(const BoxF& box, const Icon& icon);

    void connectIsToggled(std::function<bool()> callback);
    void render() override;

private:
    std::function<bool()> is_toggled_;
};

// FIXME: Diamond proplem: can't be inherited from FramedWindow
class DraggableWindow : public AButton
{
	public:
		explicit DraggableWindow(const BoxF& box, const IRenderer::Color& background = IRenderer::Color::LIGHT_GRAY);

		void setBackground(const IRenderer::Color& background) const;

		void render() override;

	private:
		ID window_id_;
};

class [[deprecated]] MoveableButton : public StandardButton
{
public:
    MoveableButton(const BoxF& box, const Icon& icon);

    void move(const Vec2F& center);
};

class ASwitcher : public TWidget
{
private:
    std::optional<ID> toggled_button_;

protected:
    Signal<ID> on_switch_;
    Signal<ID> on_hover_;

    ID addToggleButton(const BoxF& box, const Icon& icon);

public:
    std::optional<ID> toggledButton() const;
    void              setToggledButton(std::optional<ID> button);

    virtual ID addButton(const Icon& icon) = 0;
    void       connectOnSwitch(std::function<void(ID)> callback);
    // FIXME: onHover changed
    void       connectOnHover(std::function<void(ID)> callback);

    void render() override final;
    bool processEvent(const IInputPump::Event& event) override final;
};

class HorizontalSwitcher : public ASwitcher
{
private:
    const Vec2F button_size_;

public:
    explicit HorizontalSwitcher(const BoxF& top_left_button_box);

    ID addButton(const Icon& icon) override final;
};

class VerticalSwitcher : public ASwitcher
{
private:
    const Vec2F button_size_;

public:
    explicit VerticalSwitcher(const BoxF& top_left_button_box);

    ID addButton(const Icon& icon) override final;
};

class Slider : public FramedWindow
{
public:
    explicit Slider(const Vec2F& left_top, float value = 0.0F);

    void  connectOnTuning(std::function<void(float)> callback);
    void  setValue(float value);
    float value() const;

protected:
    inline static const auto WIDGET_SIZE        = Vec2F(50.0F, 100.0F);
    inline static const auto SLIDER_BUTTON_SIZE = Vec2F(50.0F, 10.0F);

private:
    ID            slider_button_id_;
    float         value_;
    Signal<float> on_tuning_;
};

class [[deprecated]] CaptionedSlider : public Slider
{
public:
    using CaptionCallback = Text();

    explicit CaptionedSlider(std::function<CaptionCallback> get_caption, const Vec2F& left_top, float value = 0.0F);

    void render() override;

protected:
    inline static const auto CAPTION_SIZE = Vec2F(WIDGET_SIZE.x(), 12.0F);

private:
    ID                             text_window_id_;
    std::function<CaptionCallback> get_caption_;
};

} // namespace MartAlx::UIFW
