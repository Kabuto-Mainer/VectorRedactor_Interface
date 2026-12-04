#include "include/Document.hpp"

#include "Common/IRendererEx1.hpp"
#include "Common/IShapeFactory.hpp"
#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDesktop.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/IToolManager.hpp"
#include "Interfaces/Package.hpp"
#include "export/ICamera.hpp"
#include "export/IHistory.hpp"
#include "kabuto/JSON/export/IJSON.hpp"
#include "kabuto/UIFW/export/IUIFramework.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace Kabuto
{

namespace Document
{

namespace
{

constexpr const char* DOCUMENT_CONFIG_FILENAME = "Document.json";

struct DocumentConfig
{
    float       min_scale         = ICamera::MIN_SCALE;
    float       max_scale         = ICamera::MAX_SCALE;
    float       window_left       = 156.0F;
    float       window_top        = 88.0F;
    float       window_width      = 1'748.0F;
    float       window_height     = 852.0F;
    float       viewport_width    = 1'748.0F;
    float       viewport_height   = 824.0F;
    float       canvas_width      = 1'920.0F;
    float       canvas_height     = 1'080.0F;
    float       scrollbar_size    = 16.0F;
    float       ui_margin         = 8.0F;
    float       zoom_panel_width  = 320.0F;
    float       zoom_panel_height = 30.0F;
    float       zoom_step         = 0.25F;
    std::string title             = "Документ";
};

std::filesystem::path executableDirectory()
{
    std::error_code             error;
    const std::filesystem::path self = std::filesystem::read_symlink("/proc/self/exe", error);
    if (!error && !self.empty())
    {
        return self.parent_path();
    }

    return std::filesystem::current_path(error);
}

std::filesystem::path configFilePath()
{
    return executableDirectory() / "config" / DOCUMENT_CONFIG_FILENAME;
}

float readFloat(const Kabuto::IJSON::Value& root, const char* field, float fallback)
{
    const auto value = root.get<Kabuto::IJSON::TypeValue::FLOAT>(field);
    if (!value)
    {
        return fallback;
    }

    const float number = value->getValue();
    return std::isfinite(number) ? number : fallback;
}

std::string readString(const Kabuto::IJSON::Value& root, const char* field, const std::string& fallback)
{
    const auto value = root.get<Kabuto::IJSON::TypeValue::STRING>(field);
    if (!value || value->getValue().empty())
    {
        return fallback;
    }

    return value->getValue();
}

Kabuto::IJSON* queryJSON()
{
    Kabuto::IJSON* json = nullptr;
    if (ApplicationCore::instance().queryInterface(Kabuto::IID_JSON, reinterpret_cast<void**>(&json)) !=
        ApplicationCore::Error::SUCCESS)
    {
        return nullptr;
    }
    return json;
}

DocumentConfig loadDocumentConfig(const std::filesystem::path& path)
{
    DocumentConfig config;

    Kabuto::IJSON* json = queryJSON();
    if (json == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING,
                             "Document config '%s': IJSON is not available, using defaults", path.string().c_str());
        return config;
    }

    const std::optional<Kabuto::IJSON::Value> root = json->parse(path.string());
    if (!root)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING,
                             "Document config '%s' not found or invalid, using defaults", path.string().c_str());
        return config;
    }

    config.min_scale         = readFloat(*root, "min_scale", config.min_scale);
    config.max_scale         = readFloat(*root, "max_scale", config.max_scale);
    config.window_left       = readFloat(*root, "window_left", config.window_left);
    config.window_top        = readFloat(*root, "window_top", config.window_top);
    config.window_width      = readFloat(*root, "window_width", config.window_width);
    config.window_height     = readFloat(*root, "window_height", config.window_height);
    config.viewport_width    = readFloat(*root, "viewport_width", config.viewport_width);
    config.viewport_height   = readFloat(*root, "viewport_height", config.viewport_height);
    config.canvas_width      = readFloat(*root, "canvas_width", config.viewport_width);
    config.canvas_height     = readFloat(*root, "canvas_height", config.viewport_height);
    config.scrollbar_size    = readFloat(*root, "scrollbar_size", config.scrollbar_size);
    config.ui_margin         = readFloat(*root, "ui_margin", config.ui_margin);
    config.zoom_panel_width  = readFloat(*root, "zoom_panel_width", config.zoom_panel_width);
    config.zoom_panel_height = readFloat(*root, "zoom_panel_height", config.zoom_panel_height);
    config.zoom_step         = readFloat(*root, "zoom_step", config.zoom_step);
    config.title             = readString(*root, "title", config.title);

    if (config.min_scale <= 0.0F ||
        config.max_scale <= config.min_scale ||
        config.window_width <= 0.0F ||
        config.window_height <= 0.0F ||
        config.viewport_width <= 0.0F ||
        config.viewport_height <= 0.0F ||
        config.canvas_width <= 0.0F ||
        config.canvas_height <= 0.0F ||
        config.scrollbar_size <= 0.0F ||
        config.ui_margin < 0.0F ||
        config.zoom_panel_width <= 0.0F ||
        config.zoom_panel_height <= 0.0F ||
        config.zoom_step <= 0.0F)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "Document config '%s': invalid values, using defaults",
                             path.string().c_str());
        return DocumentConfig{};
    }

    return config;
}

Vec2F clampScaling(const Vec2F& scaling, float min_scale, float max_scale)
{
    return Vec2F{std::clamp(scaling.x(), min_scale, max_scale), std::clamp(scaling.y(), min_scale, max_scale)};
}

enum class HistoryAction
{
    UNDO,
    REDO,
};

std::optional<HistoryAction> historyAction(const IInputPump::EventKeyboard& keyboard)
{
    using Key      = IInputPump::EventKeyboard::Key;
    using Modifier = IInputPump::EventKeyboard::Modifier;
    using Type     = IInputPump::EventKeyboard::Type;

    if (keyboard.type() != Type::KEY_DOWN)
    {
        return std::nullopt;
    }

    auto& modifiers = const_cast<IInputPump::EventKeyboard&>(keyboard);

    const bool ctrl = modifiers.hasModifiers(Modifier::LEFT_CTRL) || modifiers.hasModifiers(Modifier::RIGHT_CTRL);
    if (!ctrl)
    {
        return std::nullopt;
    }

    if (keyboard.key() == Key::Z)
    {
        const bool shift =
            modifiers.hasModifiers(Modifier::LEFT_SHIFT) || modifiers.hasModifiers(Modifier::RIGHT_SHIFT);
        return shift ? HistoryAction::REDO : HistoryAction::UNDO;
    }

    if (keyboard.key() == Key::Y)
    {
        return HistoryAction::REDO;
    }

    return std::nullopt;
}

bool isFiniteBox(const BoxF& box)
{
    return std::isfinite(box.left()) &&
           std::isfinite(box.top()) &&
           std::isfinite(box.right()) &&
           std::isfinite(box.bottom());
}

BoxF uniteBox(const BoxF& left, const BoxF& right)
{
    return BoxF(std::min(left.left(), right.left()), std::min(left.top(), right.top()),
                std::max(left.right(), right.right()), std::max(left.bottom(), right.bottom()));
}

BoxF transformBox(const BoxF& box, const Vec2F& scale, const Vec2F& shift)
{
    const Vec2F first  = shift + box.topLeft().cwiseProduct(scale);
    const Vec2F second = shift + box.bottomRight().cwiseProduct(scale);

    return BoxF(std::min(first.x(), second.x()), std::min(first.y(), second.y()), std::max(first.x(), second.x()),
                std::max(first.y(), second.y()));
}

std::string scaleLabel(float scale)
{
    return std::to_string(static_cast<long long>(std::llround(scale * 100.0F))) + "%";
}

class BoundsVisitor final : public IDocument::Visitor
{
public:
    bool visit(IDocument::TShape& shape) override
    {
        return accumulate(shape);
    }

    bool visit(const IDocument::TShape& shape) override
    {
        return accumulate(shape);
    }

    std::optional<BoxF> bounds;

private:
    bool accumulate(const IDocument::TShape& shape)
    {
        const BoxF box = shape.axesAlignedBoundingBox();
        if (!isFiniteBox(box))
        {
            return true;
        }

        bounds = bounds ? uniteBox(*bounds, box) : box;
        return true;
    }
}; // class BoundsVisitor

class TDocumentOverlay final : public TObject
{
public:
    TDocumentOverlay(const DocumentConfig& config, IUIFramework& framework, ICamera& camera, IDocument& document);

    bool  processEvent(const IInputPump::Event& event) override;
    void  render() override;
    Vec2F mapLocalToGlobal(const Vec2F& pos) const override;
    Vec2F mapGlobalToLocal(const Vec2F& pos) const override;

private:
    BoxF                viewport() const;
    std::optional<BoxF> contentScreenBounds() const;
    void                syncControls();
    void                applyHorizontal(float value);
    void                applyVertical(float value);
    void                applyScale(float target);
    void                zoomBy(float delta);
    float               normalizedScale() const;
    float               scaleFromNormalized(float value) const;

    DocumentConfig           config_;
    ICamera&                 camera_;
    IDocument&               document_;
    IUIFramework::ScrollBar* horizontal_  = nullptr;
    IUIFramework::ScrollBar* vertical_    = nullptr;
    IUIFramework::Slider*    zoom_slider_ = nullptr;
    IUIFramework::Label*     zoom_label_  = nullptr;
    bool                     syncing_     = false;
}; // class TDocumentOverlay

inline TDocumentOverlay::TDocumentOverlay(const DocumentConfig& config, IUIFramework& framework, ICamera& camera,
                                          IDocument& document) : config_(config), camera_(camera), document_(document)
{
    const float width  = config_.viewport_width;
    const float height = config_.viewport_height;
    const float size   = config_.scrollbar_size;

    IUIFramework::ScrollBarDescription horizontal_description;
    horizontal_description.box           = BoxF(0.0F, height - size, width - size, height);
    horizontal_description.direction     = IUIFramework::Direction::HORIZONTAL;
    horizontal_description.visible_range = 1.0F;
    horizontal_description.on_change     = [this](float value)
    {
        if (!syncing_)
        {
            applyHorizontal(value);
        }
    };

    std::unique_ptr<IUIFramework::ScrollBar> horizontal = framework.create(horizontal_description);
    if (horizontal)
    {
        horizontal_ = horizontal.get();
        addChild(std::move(horizontal));
    }

    IUIFramework::ScrollBarDescription vertical_description;
    vertical_description.box           = BoxF(width - size, 0.0F, width, height - size);
    vertical_description.direction     = IUIFramework::Direction::VERTICAL;
    vertical_description.visible_range = 1.0F;
    vertical_description.on_change     = [this](float value)
    {
        if (!syncing_)
        {
            applyVertical(value);
        }
    };

    std::unique_ptr<IUIFramework::ScrollBar> vertical = framework.create(vertical_description);
    if (vertical)
    {
        vertical_ = vertical.get();
        addChild(std::move(vertical));
    }

    const float button = config_.zoom_panel_height;
    const float label  = 64.0F;
    const float gap    = 6.0F;
    const float slider = std::max(40.0F, config_.zoom_panel_width - 2.0F * button - label - 3.0F * gap);
    const float total  = 2.0F * button + slider + label + 3.0F * gap;
    const float left   = std::max(config_.ui_margin, width - size - config_.ui_margin - total);
    const float top    = std::max(config_.ui_margin, height - size - config_.ui_margin - button);

    float x = left;

    IUIFramework::ButtonDescription zoom_out_description;
    zoom_out_description.box  = BoxF(x, top, x + button, top + button);
    zoom_out_description.text = "-";
    zoom_out_description.on_press.callbacks.emplace_back([this] { zoomBy(-1.0F); });

    std::unique_ptr<IUIFramework::Button> zoom_out = framework.create(zoom_out_description);
    if (zoom_out)
    {
        addChild(std::move(zoom_out));
    }
    x += button + gap;

    IUIFramework::SliderDescription zoom_description;
    zoom_description.box       = BoxF(x, top, x + slider, top + button);
    zoom_description.value     = 0.0F;
    zoom_description.on_change = [this](float value)
    {
        if (!syncing_)
        {
            applyScale(scaleFromNormalized(value));
        }
    };

    std::unique_ptr<IUIFramework::Slider> zoom_slider = framework.create(zoom_description);
    if (zoom_slider)
    {
        zoom_slider_ = zoom_slider.get();
        addChild(std::move(zoom_slider));
    }
    x += slider + gap;

    IUIFramework::ButtonDescription zoom_in_description;
    zoom_in_description.box  = BoxF(x, top, x + button, top + button);
    zoom_in_description.text = "+";
    zoom_in_description.on_press.callbacks.emplace_back([this] { zoomBy(1.0F); });

    std::unique_ptr<IUIFramework::Button> zoom_in = framework.create(zoom_in_description);
    if (zoom_in)
    {
        addChild(std::move(zoom_in));
    }
    x += button + gap;

    IUIFramework::LabelDescription label_description;
    label_description.box  = BoxF(x, top, x + label, top + button);
    label_description.text = "100%";
    label_description.role = IUIFramework::Role::PRIMARY;

    std::unique_ptr<IUIFramework::Label> zoom_label = framework.create(label_description);
    if (zoom_label)
    {
        zoom_label_ = zoom_label.get();
        addChild(std::move(zoom_label));
    }
}

inline bool TDocumentOverlay::processEvent(const IInputPump::Event& event)
{
    return processEventChildren(event);
}

inline void TDocumentOverlay::render()
{
    syncControls();
    renderChildren();
}

inline Vec2F TDocumentOverlay::mapLocalToGlobal(const Vec2F& pos) const
{
    if (parent() == nullptr)
    {
        return pos;
    }
    return parent()->mapLocalToGlobal(pos);
}

inline Vec2F TDocumentOverlay::mapGlobalToLocal(const Vec2F& pos) const
{
    if (parent() == nullptr)
    {
        return pos;
    }
    return parent()->mapGlobalToLocal(pos);
}

inline BoxF TDocumentOverlay::viewport() const
{
    return BoxF(0.0F, 0.0F, config_.viewport_width, config_.viewport_height);
}

inline std::optional<BoxF> TDocumentOverlay::contentScreenBounds() const
{
    BoundsVisitor visitor;
    document_.accept(visitor);

    BoxF bounds(0.0F, 0.0F, config_.canvas_width, config_.canvas_height);
    if (visitor.bounds)
    {
        bounds = uniteBox(bounds, *visitor.bounds);
    }

    const Vec2F scale = camera_.scale();
    const Vec2F shift = camera_.shift();
    if (!std::isfinite(scale.x()) ||
        !std::isfinite(scale.y()) ||
        !std::isfinite(shift.x()) ||
        !std::isfinite(shift.y()))
    {
        return std::nullopt;
    }

    const BoxF screen = transformBox(bounds, scale, shift);
    return isFiniteBox(screen) ? std::optional<BoxF>(screen) : std::nullopt;
}

inline void TDocumentOverlay::syncControls()
{
    if (syncing_)
    {
        return;
    }

    const BoxF view   = viewport();
    BoxF       extent = view;

    if (const std::optional<BoxF> content = contentScreenBounds())
    {
        extent = uniteBox(view, *content);
    }

    const float scrollable_x = std::max(0.0F, extent.size().x() - view.size().x());
    const float scrollable_y = std::max(0.0F, extent.size().y() - view.size().y());

    const float value_x = scrollable_x > 0.0F ? (view.left() - extent.left()) / scrollable_x : 0.0F;
    const float value_y = scrollable_y > 0.0F ? (view.top() - extent.top()) / scrollable_y : 0.0F;

    syncing_ = true;

    if (horizontal_)
    {
        horizontal_->setVisibleRange(view.size().x() / std::max(extent.size().x(), 1.0F));
        horizontal_->setValue(value_x);
        horizontal_->setEnabled(scrollable_x > 0.0F);
    }

    if (vertical_)
    {
        vertical_->setVisibleRange(view.size().y() / std::max(extent.size().y(), 1.0F));
        vertical_->setValue(value_y);
        vertical_->setEnabled(scrollable_y > 0.0F);
    }

    if (zoom_slider_)
    {
        zoom_slider_->setValue(normalizedScale());
    }

    if (zoom_label_)
    {
        zoom_label_->setText(scaleLabel(camera_.scale().x()));
    }

    syncing_ = false;
}

inline void TDocumentOverlay::applyHorizontal(float value)
{
    const BoxF view   = viewport();
    BoxF       extent = view;

    if (const std::optional<BoxF> content = contentScreenBounds())
    {
        extent = uniteBox(view, *content);
    }

    const float scrollable = extent.size().x() - view.size().x();
    const Vec2F scale      = camera_.scale();
    if (scrollable <= 0.0F || scale.x() <= 0.0F)
    {
        return;
    }

    const float screen_left = extent.left() + std::clamp(value, 0.0F, 1.0F) * scrollable;
    const Vec2F shift       = camera_.shift();
    const float world_left  = (screen_left - shift.x()) / scale.x();

    camera_.setShift(Vec2F(view.left() - world_left * scale.x(), shift.y()));
}

inline void TDocumentOverlay::applyVertical(float value)
{
    const BoxF view   = viewport();
    BoxF       extent = view;

    if (const std::optional<BoxF> content = contentScreenBounds())
    {
        extent = uniteBox(view, *content);
    }

    const float scrollable = extent.size().y() - view.size().y();
    const Vec2F scale      = camera_.scale();
    if (scrollable <= 0.0F || scale.y() <= 0.0F)
    {
        return;
    }

    const float screen_top = extent.top() + std::clamp(value, 0.0F, 1.0F) * scrollable;
    const Vec2F shift      = camera_.shift();
    const float world_top  = (screen_top - shift.y()) / scale.y();

    camera_.setShift(Vec2F(shift.x(), view.top() - world_top * scale.y()));
}

inline void TDocumentOverlay::applyScale(float target)
{
    const float current = camera_.scale().x();
    if (current <= 0.0F)
    {
        return;
    }

    camera_.setScale(target, viewport().center());
}

inline void TDocumentOverlay::zoomBy(float direction)
{
    const float step   = std::max(0.01F, config_.zoom_step);
    const float factor = direction > 0.0F ? 1.0F + step : 1.0F / (1.0F + step);

    applyScale(camera_.scale().x() * factor);
}

inline float TDocumentOverlay::normalizedScale() const
{
    const float minimum = std::log(config_.min_scale);
    const float maximum = std::log(config_.max_scale);
    const float current = std::clamp(camera_.scale().x(), config_.min_scale, config_.max_scale);

    return std::clamp((std::log(current) - minimum) / (maximum - minimum), 0.0F, 1.0F);
}

inline float TDocumentOverlay::scaleFromNormalized(float value) const
{
    const float minimum = std::log(config_.min_scale);
    const float maximum = std::log(config_.max_scale);

    return std::exp(minimum + (maximum - minimum) * std::clamp(value, 0.0F, 1.0F));
}

class TDocumentView final : public TWidget
{
public:
    TDocumentView(const DocumentConfig& config, IUIFramework& framework, CDocument& document)
    {
        auto document_node = std::make_unique<TDocument>();
        document_node_     = document_node.get();
        addChild(std::move(document_node));
        addChild(std::make_unique<TDocumentOverlay>(config, framework, document, document));
    }

    TDocument& documentNode() const
    {
        return *document_node_;
    }

    bool processEvent(const IInputPump::Event& event) override
    {
        if (const auto* mouse = std::get_if<IInputPump::EventMouse>(&event))
        {
            const bool inside = bounds().contains(mouse->cursorPos());
            switch (mouse->type())
            {
                case IInputPump::EventMouse::Type::LEFT_BUTTON_PRESSING:
                    if (!inside)
                    {
                        captured_ = false;
                        return false;
                    }
                    captured_ = true;
                    break;
                case IInputPump::EventMouse::Type::LEFT_BUTTON_RELEASING:
                    if (!captured_ && !inside)
                    {
                        return false;
                    }
                    captured_ = false;
                    return processEventChildren(event);
                default:
                    if (!inside && !captured_)
                    {
                        return false;
                    }
                    break;
            }
        }

        return processEventChildren(event);
    }

    void render() override
    {
        Common::IRendererEx1* clip = nullptr;
        if (ApplicationCore::instance().queryInterface(Common::IID_RENDERER_EX1, reinterpret_cast<void**>(&clip)) !=
            ApplicationCore::Error::SUCCESS)
        {
            clip = nullptr;
        }

        if (clip != nullptr)
        {
            clip->pushClip(bounds());
        }

        renderChildren();

        if (clip != nullptr)
        {
            clip->popClip();
        }
    }

private:
    BoxF bounds() const
    {
        return BoxF(mapLocalToGlobal(Vec2F(0.0F, 0.0F)), mapLocalToGlobal(box().size()));
    }

    TDocument* document_node_ = nullptr;
    bool       captured_      = false;
}; // class TDocumentView

} // namespace

CDocument::CDocument()
{
    const DocumentConfig config = loadDocumentConfig(configFilePath());
    min_scale_                  = config.min_scale;
    max_scale_                  = config.max_scale;
}

/* TDocument */

void TDocument::addShape(std::unique_ptr<IDocument::TShape> shape)
{
    if (!shape)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Document can't add null shape");
        return;
    }

    addChild(std::move(shape));
}

void TDocument::removeShape(TObject::ID shape_id)
{
    removeObject(shape_id);
}

bool TDocument::addObject(std::unique_ptr<TObject> object)
{
    if (!object)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Document can't add null object");
        return false;
    }

    addChild(std::move(object));
    return true;
}

void TDocument::removeObject(TObject::ID object_id)
{
    children().remove_if([object_id](const std::unique_ptr<TObject>& child)
                         { return child != nullptr && child->id() == object_id; });
}

std::optional<TObject::ID> TDocument::hitTest(const Vec2F& pos)
{
    for (auto child = children().rbegin(); child != children().rend(); ++child)
    {
        auto* shape = dynamic_cast<IDocument::TShape*>(child->get());
        if (shape != nullptr && shape->hitTest(pos))
        {
            return shape->id();
        }
    }

    return std::nullopt;
}

void TDocument::accept(IDocument::Visitor& visitor) const
{
    for (const auto& child : children())
    {
        const auto* shape = dynamic_cast<const IDocument::TShape*>(child.get());
        if (shape != nullptr && !visitor.visit(*shape))
        {
            return;
        }
    }
}

bool TDocument::processEvent(const IInputPump::Event& event)
{
    if (const auto* keyboard = std::get_if<IInputPump::EventKeyboard>(&event))
    {
        if (const auto action = historyAction(*keyboard))
        {
            Kabuto::IHistory* history = nullptr;
            if (ApplicationCore::instance().queryInterface(Kabuto::IID_HISTORY, reinterpret_cast<void**>(&history)) ==
                    ApplicationCore::Error::SUCCESS &&
                history != nullptr)
            {
                if (action == HistoryAction::REDO)
                {
                    history->redo();
                }
                else
                {
                    history->undo();
                }
            }

            return true;
        }
    }

    IToolManager* tool_manager = nullptr;

    auto result = ApplicationCore::instance().queryInterface(IID_TOOL_MANAGER, reinterpret_cast<void**>(&tool_manager));
    if (result != ApplicationCore::Error::SUCCESS || tool_manager == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "IToolManager not founded");
        return false;
    }

    return tool_manager->processEvent(event);
}

void TDocument::render()
{
    renderChildren();
}

Vec2F TDocument::mapLocalToGlobal(const Vec2F& pos) const
{
    if (parent() == nullptr)
    {
        return pos;
    }

    return parent()->mapLocalToGlobal(transform().transformPoint(pos));
}

Vec2F TDocument::mapGlobalToLocal(const Vec2F& pos) const
{
    if (parent() == nullptr)
    {
        return pos;
    }
    return transform().inverted().transformPoint(parent()->mapGlobalToLocal(pos));
}

/* CDocument */

CDocument& CDocument::instance()
{
    static CDocument document;
    return document;
}

TDocument* CDocument::node() const
{
    auto node = ApplicationCore::instance().findObject(document_id_);

    if (node == nullptr || node != document_node_)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Disconnect between raw documentNode and documentID");
        return nullptr;
    }
    return static_cast<TDocument*>(node);
}

void CDocument::bindNode(TDocument& document)
{
    document_node_ = &document;
    document_id_   = document.id();
}

void CDocument::unbindNode()
{
    document_node_ = nullptr;
}

void CDocument::addShape(std::unique_ptr<TShape> shape)
{
    if (node() != nullptr)
    {
        document_node_->addShape(std::move(shape));
    }
}

void CDocument::removeShape(TObject::ID shape_id)
{
    removeObject(shape_id);
}

bool CDocument::addObject(std::unique_ptr<TObject> object)
{
    if (node() == nullptr)
    {
        return false;
    }

    return document_node_->addObject(std::move(object));
}

void CDocument::removeObject(TObject::ID object_id)
{
    if (node() != nullptr)
    {
        document_node_->removeObject(object_id);
    }
}

std::optional<TObject::ID> CDocument::hitTest(const Vec2F& pos)
{
    if (node() != nullptr)
    {
        return document_node_->hitTest(pos);
    }

    return std::nullopt;
}

void CDocument::accept(Visitor& visitor) const
{
    if (node() != nullptr)
    {
        document_node_->accept(visitor);
    }
}

void CDocument::addScale(float scale)
{
    if (node() != nullptr)
    {
        auto past = node()->scaling();
        node()->setScaling(clampScaling(past + Vec2F(1, 1) * scale, min_scale_, max_scale_));
    }
}

void CDocument::addScaleAt(float scale, const Vec2F& anchor)
{
    if (node() == nullptr)
    {
        return;
    }

    const Vec2F past = node()->scaling();
    const Vec2F next = clampScaling(past + Vec2F(1, 1) * scale, min_scale_, max_scale_);

    const Vec2F translation = node()->translation();
    node()->setScaling(next);

    if (past.x() <= 0.0F)
    {
        return;
    }

    node()->setTranslation(anchor - (anchor - translation) * (next.x() / past.x()));
}

void CDocument::setScale(float scale, const Vec2F& anchor)
{
    if (node() == nullptr)
    {
        return;
    }

    const Vec2F past = node()->scaling();
    const Vec2F next = clampScaling(Vec2F(scale, scale), min_scale_, max_scale_);

    const Vec2F translation = node()->translation();
    node()->setScaling(next);

    if (past.x() <= 0.0F)
    {
        return;
    }

    node()->setTranslation(anchor - (anchor - translation) * (next.x() / past.x()));
}

void CDocument::addShift(const Vec2F& shift)
{
    if (node() != nullptr)
    {
        node()->translate(shift);
    }
}

void CDocument::setShift(const Vec2F& shift)
{
    if (node() != nullptr)
    {
        node()->setTranslation(shift);
    }
}

Vec2F CDocument::scale() const
{
    if (node() == nullptr)
    {
        return Vec2F(1.0F, 1.0F);
    }

    return node()->scaling();
}

Vec2F CDocument::shift() const
{
    if (node() == nullptr)
    {
        return Vec2F(0.0F, 0.0F);
    }

    return node()->translation();
}

void CDocument::reset()
{
    if (node() != nullptr)
    {
        node()->setScaling(Vec2F(1, 1));
        node()->setRotation(0.0F);
        node()->setTranslation(Vec2F(0, 0));
    }
}

Vec2F CDocument::mapGlobalToLocal(const Vec2F& pos) const
{
    if (node() == nullptr)
    {
        return pos;
    }

    return node()->mapGlobalToLocal(pos);
}

Vec2F CDocument::mapLocalToGlobal(const Vec2F& pos) const
{
    if (node() == nullptr)
    {
        return pos;
    }

    return node()->mapLocalToGlobal(pos);
}

namespace
{

Common::IShapeFactory* queryShapeFactory()
{
    Common::IShapeFactory* factory = nullptr;
    if (ApplicationCore::instance().queryInterface(Common::IID_SHAPE_FACTORY, reinterpret_cast<void**>(&factory)) !=
        ApplicationCore::Error::SUCCESS)
    {
        return nullptr;
    }
    return factory;
}

class CollectIdsVisitor final : public IDocument::Visitor
{
public:
    bool visit(IDocument::TShape& shape) override
    {
        ids_.push_back(shape.id());
        return true;
    }

    bool visit(const IDocument::TShape& shape) override
    {
        ids_.push_back(shape.id());
        return true;
    }

    std::vector<TObject::ID> ids_;
}; // class CollectIdsVisitor

} // namespace

/* CHistory */

CHistory& CHistory::instance()
{
    static CHistory history;
    return history;
}

CHistory::CHistory() : directory_(executableDirectory() / ".history")
{
    /* Drop stale snapshots left over from a previous (possibly crashed) run. */
    std::error_code error;
    std::filesystem::remove_all(directory_, error);
}

CHistory::~CHistory()
{
    std::error_code error;
    std::filesystem::remove_all(directory_, error);
}

std::filesystem::path CHistory::snapshotPath(std::size_t index) const
{
    return directory_ / ("snapshot_" + std::to_string(index));
}

void CHistory::dropRedoTail()
{
    if (position_ + 1 >= snapshots_.size())
    {
        return;
    }

    for (std::size_t index = position_ + 1; index < snapshots_.size(); ++index)
    {
        std::error_code error;
        std::filesystem::remove(snapshots_[index], error);
    }

    snapshots_.erase(snapshots_.begin() + static_cast<std::ptrdiff_t>(position_ + 1), snapshots_.end());
}

void CHistory::clearDocument()
{
    CollectIdsVisitor visitor;
    CDocument::instance().accept(visitor);

    for (const TObject::ID id : visitor.ids_)
    {
        CDocument::instance().removeShape(id);
    }
}

void CHistory::restore(const std::filesystem::path& path)
{
    clearDocument();

    Common::IShapeFactory* factory = queryShapeFactory();
    if (factory != nullptr)
    {
        factory->load(path.string());
    }
}

void CHistory::commit()
{
    Common::IShapeFactory* factory = queryShapeFactory();
    if (factory == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR,
                             "History can't find the shape factory to save a snapshot");
        return;
    }

    std::error_code error;
    std::filesystem::create_directories(directory_, error);

    dropRedoTail();

    const std::filesystem::path path = snapshotPath(next_index_++);
    if (!factory->save(path.string()))
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "History can't save a document snapshot");
        return;
    }

    snapshots_.push_back(path);
    position_ = snapshots_.size() - 1;
}

void CHistory::undo()
{
    if (position_ == 0)
    {
        return;
    }

    --position_;
    restore(snapshots_[position_]);
}

void CHistory::redo()
{
    if (position_ + 1 >= snapshots_.size())
    {
        return;
    }

    ++position_;
    restore(snapshots_[position_]);
}

}; // namespace Document

}; // namespace Kabuto

namespace
{

} // namespace

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    ApplicationCore& core = ApplicationCore::instance();

    IRenderer* renderer = nullptr;
    if (core.queryInterface(IID_RENDERER, reinterpret_cast<void**>(&renderer)) != ApplicationCore::Error::SUCCESS ||
        renderer == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Document can't find the renderer");
        return false;
    }

    IDesktop* desktop = nullptr;
    if (core.queryInterface(IID_DESKTOP, reinterpret_cast<void**>(&desktop)) != ApplicationCore::Error::SUCCESS ||
        desktop == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Document can't find the desktop");
        return false;
    }

    Kabuto::Document::CDocument& document = Kabuto::Document::CDocument::instance();

    Kabuto::IUIFramework* framework = nullptr;
    if (core.queryInterface(Kabuto::IID_IUIFramework, reinterpret_cast<void**>(&framework)) !=
            ApplicationCore::Error::SUCCESS ||
        framework == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING,
                             "Document can't find the UI framework; falling back to a full-screen document");
        framework = nullptr;
    }

    Kabuto::Document::DocumentConfig config = Kabuto::Document::loadDocumentConfig(Kabuto::Document::configFilePath());

    std::unique_ptr<TObject> host;
    TObject::ID              host_id = 0;

    if (framework != nullptr)
    {
        Kabuto::IUIFramework::WindowMenuDescription window_description;
        window_description.box   = BoxF(config.window_left, config.window_top, config.window_left + config.window_width,
                                        config.window_top + config.window_height);
        window_description.label = config.title;
        window_description.role  = Kabuto::IUIFramework::Role::DEFAULT;
        window_description.fixed = true;

        std::unique_ptr<Kabuto::IUIFramework::WindowMenu> window = framework->create(window_description);
        if (window == nullptr)
        {
            ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Document can't create its window");
            return false;
        }

        const BoxF content     = window->contentBox();
        config.viewport_width  = content.size().x();
        config.viewport_height = content.size().y();

        auto view = std::make_unique<Kabuto::Document::TDocumentView>(config, *framework, document);
        view->setBox(content);
        document.bindNode(view->documentNode());

        window->add(std::move(view));
        host    = std::move(window);
        host_id = host->id();
    }
    else
    {
        auto document_node = std::make_unique<Kabuto::Document::TDocument>();
        document.bindNode(*document_node);
        host    = std::move(document_node);
        host_id = host->id();
    }

    if (host == nullptr || desktop->add(std::move(host)) != IDesktop::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Document can't be added to the desktop");
        document.unbindNode();
        return false;
    }

    const ApplicationCore::Error error_1 =
        core.registerInterface(IID_IDOCUMENT, static_cast<void*>(static_cast<IDocument*>(&document)));

    const ApplicationCore::Error error_2 =
        core.registerInterface(Kabuto::IID_ICAMERA, static_cast<void*>(static_cast<Kabuto::ICamera*>(&document)));

    const ApplicationCore::Error error_3 = core.registerInterface(
        Kabuto::IID_HISTORY, static_cast<void*>(static_cast<Kabuto::IHistory*>(&Kabuto::Document::CHistory::instance()))
    );

    const ApplicationCore::Error error_4 =
        core.registerInterface(Kabuto::IID_DOCUMENT_OBJECTS,
                               static_cast<void*>(static_cast<Kabuto::IDocumentObjects*>(&document)));

    if (error_1 != ApplicationCore::Error::SUCCESS ||
        error_2 != ApplicationCore::Error::SUCCESS ||
        error_3 != ApplicationCore::Error::SUCCESS ||
        error_4 != ApplicationCore::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Failed to register IDocument: %s",
                             ApplicationCore::strError(error_1 != ApplicationCore::Error::SUCCESS ? error_1 :
                                                       error_2 != ApplicationCore::Error::SUCCESS ? error_2 :
                                                       error_3 != ApplicationCore::Error::SUCCESS ? error_3 :
                                                                                                    error_4));

        desktop->remove(host_id);
        document.unbindNode();
        return false;
    }

    return true;
}
