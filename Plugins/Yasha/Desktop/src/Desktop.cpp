#include "Desktop.hpp"

#include "Core/ApplicationCore.hpp"
#include "Document.hpp"
#include "IStorage.hpp"
#include "Interfaces/IDocument.hpp"
#include "Interfaces/IToolManager.hpp"
#include "QueryInterface.hpp"

#include <memory>
#include <utility>
#include <variant>

IDesktop::Error Desktop::add(std::unique_ptr<TObject> object)
{
    if (object == nullptr || object->parent() != nullptr || object.get() == this)
    {
        return IDesktop::Error::INVALID_ARGS;
    }

    addChild(std::move(object));
    return IDesktop::Error::SUCCESS;
}

IDesktop::Error Desktop::remove(TObject::ID object_id)
{
    IDocument* registered_document = nullptr;
    if (ApplicationCore::instance().queryInterface(IID_IDOCUMENT, reinterpret_cast<void**>(&registered_document)) ==
        ApplicationCore::Error::SUCCESS)
    {
        const auto* document_controller = dynamic_cast<const Yasha::CDocument*>(registered_document);
        if (document_controller != nullptr && document_controller->widget().id() == object_id)
        {
            return IDesktop::Error::INVALID_ARGS;
        }
    }

    for (auto it = children().begin(); it != children().end(); ++it)
    {
        if ((*it)->id() == object_id)
        {
            children().erase(it);
            return IDesktop::Error::SUCCESS;
        }
    }
    return IDesktop::Error::OBJECT_NOT_FOUND;
}

bool Desktop::processEvent(const IInputPump::Event& event)
{

    auto* storage = queryInterface<Yasha::IDocumentStorage>(Yasha::IID_DOCUMENT_STORAGE);

    if (std::holds_alternative<IInputPump::EventQuit>(event))
    {
        storage->saveTo(file_path_);
        ApplicationCore::instance().stop();
        return true;
    }

    if (const auto* key = std::get_if<IInputPump::EventKeyboard>(&event);
        key != nullptr &&
        key->type() == IInputPump::EventKeyboard::Type::KEY_DOWN &&
        key->key() == IInputPump::EventKeyboard::Key::S)
    {
        auto keyboard = *key;
        if (keyboard.hasModifiers(IInputPump::EventKeyboard::Modifier::LEFT_CTRL) ||
            keyboard.hasModifiers(IInputPump::EventKeyboard::Modifier::RIGHT_CTRL))
        {
            if (storage != nullptr)
            {
                storage->saveTo(file_path_);
            }
            return true;
        }
    }

    if (processEventChildren(event))
    {
        return true;
    }

    IToolManager* manager = nullptr;
    if (ApplicationCore::instance().queryInterface(IID_TOOL_MANAGER, reinterpret_cast<void**>(&manager)) ==
            ApplicationCore::Error::SUCCESS &&
        manager != nullptr)
    {
        return manager->processEvent(event);
    }
    return false;
}

void Desktop::render()
{
    renderChildren();
}

ApplicationCore::Error initializeDesktop(std::string file_path)
{
    auto& core     = ApplicationCore::instance();
    void* existing = nullptr;

    if (core.queryInterface(IID_DESKTOP, &existing) == ApplicationCore::Error::SUCCESS)
    {
        return ApplicationCore::Error::INTERFACE_ALREADY_EXISTS;
    }

    auto                             desktop = std::make_unique<Desktop>(std::move(file_path));
    static std::unique_ptr<CDesktop> controller;
    auto                             next_controller = std::make_unique<CDesktop>(*desktop);
    const auto error = core.registerInterface(IID_DESKTOP, static_cast<IDesktop*>(next_controller.get()));

    if (error != ApplicationCore::Error::SUCCESS)
    {
        return error;
    }

    core.pushModal(std::move(desktop));
    controller = std::move(next_controller);
    return ApplicationCore::Error::SUCCESS;
}
