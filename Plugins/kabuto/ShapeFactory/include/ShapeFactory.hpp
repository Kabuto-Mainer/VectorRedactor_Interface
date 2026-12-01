#pragma once

#include "Common/IShapeFactory.hpp"
#include "Interfaces/IDocument.hpp"

#include <functional>
#include <istream>
#include <map>
#include <memory>

namespace Kabuto
{

namespace ShapeFactory
{

class CShapeFactory final : public Common::IShapeFactory
{
public:
    bool load(const std::string& path) const override;
    bool save(const std::string& path) const override;
    void add(IDocument::TShape::TypeID type_id, Loader loader, Saver saver) override;

    static CShapeFactory& instance();

private:
    struct Item
    {
        Loader loader;
        Saver  saver;
    }; // struct Item

    std::map<IDocument::TShape::TypeID, Item> map_;

}; // class CShapeFactory

} // namespace ShapeFactory

} // namespace Kabuto
