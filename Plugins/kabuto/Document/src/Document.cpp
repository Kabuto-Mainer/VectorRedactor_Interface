#include "include/Document.hpp"

#include "Common/IShapeFactory.hpp"
#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDesktop.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/IToolManager.hpp"
#include "Interfaces/Package.hpp"
#include "export/ICamera.hpp"
#include "export/IHistory.hpp"
#include "kabuto/JSON/export/IJSON.hpp"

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
    float min_scale = ICamera::MIN_SCALE;
    float max_scale = ICamera::MAX_SCALE;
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

    config.min_scale = readFloat(*root, "min_scale", config.min_scale);
    config.max_scale = readFloat(*root, "max_scale", config.max_scale);

    if (config.min_scale <= 0.0F || config.max_scale <= config.min_scale)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING,
                             "Document config '%s': invalid scale limits, using defaults", path.string().c_str());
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
    children().remove_if([shape_id](const std::unique_ptr<TObject>& child)
                         { return child != nullptr && child->id() == shape_id; });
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
    if (node() != nullptr)
    {
        document_node_->removeShape(shape_id);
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

    /* A content point l is rendered at t + s * l, so keeping the anchor p fixed
       requires t' = p - (p - t) * s' / s */
    node()->setTranslation(anchor - (anchor - translation) * (next.x() / past.x()));
}

void CDocument::addShift(const Vec2F& shift)
{
    if (node() != nullptr)
    {
        node()->translate(shift);
    }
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

    auto  document_node = std::make_unique<Kabuto::Document::TDocument>();
    auto* node_ptr      = document_node.get();

    Kabuto::Document::CDocument& document = Kabuto::Document::CDocument::instance();
    document.bindNode(*node_ptr);

    if (desktop->add(std::move(document_node)) != IDesktop::Error::SUCCESS)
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

    if (error_1 != ApplicationCore::Error::SUCCESS ||
        error_2 != ApplicationCore::Error::SUCCESS ||
        error_3 != ApplicationCore::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Failed to register IDocument: %s",
                             ApplicationCore::strError(error_1 != ApplicationCore::Error::SUCCESS ? error_1 :
                                                       error_2 != ApplicationCore::Error::SUCCESS ? error_2 :
                                                                                                    error_3));

        desktop->remove(document_node->id());
        document.unbindNode();
        return false;
    }
    return true;
}
