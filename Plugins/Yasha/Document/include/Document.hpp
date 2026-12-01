#pragma once

#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDocument.hpp"
#include "Utils/TWidget.hpp"

#include <memory>
#include <utility>

namespace Yasha
{

class Document final : public TWidget
{
public:
    // addShape transfers ownership to the document; removeShape destroys the shape.
    void addShape(std::unique_ptr<IDocument::TShape> shape);
    void removeShape(TObject::ID shape_id);

    std::optional<TObject::ID> hitTest(const Vec2F& pos);

    // Shapes are visited in drawing order; returning false stops traversal.
    void accept(IDocument::Visitor& visitor) const;

    bool processEvent(const IInputPump::Event& event) override;
    void render() override;
};

class CDocument final : public IDocument
{
public:
    explicit CDocument(Document& document) : document_(document)
    {
    }

    void addShape(std::unique_ptr<TShape> shape) override
    {
        document_.addShape(std::move(shape));
    }
    void removeShape(TObject::ID shape_id) override
    {
        document_.removeShape(shape_id);
    }
    std::optional<TObject::ID> hitTest(const Vec2F& pos) override
    {
        return document_.hitTest(pos);
    }
    void accept(Visitor& visitor) const override
    {
        document_.accept(visitor);
    }

    Document& widget()
    {
        return document_;
    }
    const Document& widget() const
    {
        return document_;
    }

private:
    Document& document_;
};

ApplicationCore::Error initializeDocument();

} // namespace Yasha
