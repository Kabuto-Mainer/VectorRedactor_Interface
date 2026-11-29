#include "Storage.hpp"

#include "Core/ApplicationCore.hpp"
#include "IStorage.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <json/json.h>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace
{

using Shape = IDocument::TShape;

struct ShapeType
{
    std::string                             name;
    Yasha::IShapeSerializerRegistry::Loader loader;
    Yasha::IShapeSerializerRegistry::Saver  saver;
};

class SaveVisitor final : public IDocument::Visitor
{
public:
    SaveVisitor(const std::map<Shape::TypeID, ShapeType>& types, Json::Value& shapes) : types_(types), shapes_(shapes)
    {
    }

    bool visit(Shape& shape) override
    {
        return visit(static_cast<const Shape&>(shape));
    }

    bool visit(const Shape& shape) override
    {
        const auto type = types_.find(shape.tid());

        if (type == types_.end())
        {
            ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Cannot save unknown shape type %llu",
                                 static_cast<unsigned long long>(shape.tid()));
            ok_ = false;
            return false;
        }

        Json::Value item(Json::objectValue);
        if (!type->second.saver(shape, item) || !item.isObject())
        {
            ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Cannot save shape type '%s'",
                                 type->second.name.c_str());
            ok_ = false;
            return false;
        }
        item["type"] = type->second.name;

        shapes_.append(std::move(item));
        return true;
    }

    bool ok() const
    {
        return ok_;
    }

private:
    const std::map<Shape::TypeID, ShapeType>& types_;
    Json::Value&                              shapes_;
    bool                                      ok_ = true;
};

class ShapeIdsVisitor final : public IDocument::Visitor
{
public:
    bool visit(Shape& shape) override
    {
        return visit(static_cast<const Shape&>(shape));
    }
    bool visit(const Shape& shape) override
    {
        ids.push_back(shape.id());
        return true;
    }
    std::vector<TObject::ID> ids;
};

class Storage final : public Yasha::IDocumentStorage, public Yasha::IShapeSerializerRegistry
{
public:
    explicit Storage(IDocument& document) : document_(document)
    {
    }

    bool registerShape(Shape::TypeID type, std::string name, Loader loader, Saver saver) override
    {
        if (name.empty() || !loader || !saver || types_.contains(type))
        {
            return false;
        }
        for (const auto& [other_type, other] : types_)
        {
            if (other.name == name)
            {
                return false;
            }
        }
        types_.emplace(type, ShapeType{std::move(name), std::move(loader), std::move(saver)});
        return true;
    }

    bool saveTo(const std::string& path) override
    {
        if (path.empty())
        {
            return false;
        }
        Json::Value root;
        root["version"] = 1;
        root["shapes"]  = Json::arrayValue;
        SaveVisitor visitor(types_, root["shapes"]);
        document_.accept(visitor);
        if (!visitor.ok())
        {
            return false;
        }

        const std::string temporary = path + ".tmp";
        std::ofstream     file(temporary, std::ios::trunc);
        if (!file)
        {
            ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Cannot open %s for writing", temporary.c_str());
            return false;
        }
        Json::StreamWriterBuilder writer;
        file << Json::writeString(writer, root);
        file.close();
        if (!file)
        {
            ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Cannot write %s", temporary.c_str());
            return false;
        }
        std::error_code error;
        std::filesystem::rename(temporary, path, error);
        if (error)
        {
            ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Cannot save %s: %s", path.c_str(),
                                 error.message().c_str());
            return false;
        }
        ApplicationCore::log(ApplicationCore::LogLevel::OK, "Saved %s", path.c_str());
        return true;
    }

    bool loadFrom(const std::string& path) override
    {
        std::ifstream file(path);
        if (!file)
        {
            ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Cannot open %s", path.c_str());
            return false;
        }
        Json::Value             root;
        Json::CharReaderBuilder reader;
        std::string             errors;
        if (!Json::parseFromStream(reader, file, &root, &errors) ||
            !root.isObject() ||
            !root["version"].isInt() ||
            root["version"].asInt() != 1 ||
            !root["shapes"].isArray())
        {
            ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Invalid %s: %s", path.c_str(), errors.c_str());
            return false;
        }

        std::vector<std::unique_ptr<Shape>> loaded;
        for (const auto& item : root["shapes"])
        {
            if (!item.isObject() || !item["type"].isString())
            {
                ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Invalid shape in %s", path.c_str());
                return false;
            }
            const std::string name = item["type"].asString();
            const auto        type = std::find_if(types_.begin(), types_.end(),
                                                  [&name](const auto& entry) { return entry.second.name == name; });
            if (type == types_.end())
            {
                ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Required shape plugin '%s' is not loaded",
                                     name.c_str());
                return false;
            }

            auto shape = type->second.loader(item);

            if (shape == nullptr || shape->tid() != type->first)
            {
                ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Invalid '%s' shape in %s", name.c_str(),
                                     path.c_str());
                return false;
            }
            loaded.push_back(std::move(shape));
        }

        ShapeIdsVisitor visitor;
        document_.accept(visitor);

        for (const auto id : visitor.ids)
        {
            document_.removeShape(id);
        }

        for (auto& shape : loaded)
        {
            document_.addShape(std::move(shape));
        }

        ApplicationCore::log(ApplicationCore::LogLevel::OK, "Loaded %s", path.c_str());
        return true;
    }

private:
    IDocument&                         document_;
    std::map<Shape::TypeID, ShapeType> types_;
};

} // namespace

namespace Yasha
{

bool initializeStorage()
{
    auto&      core     = ApplicationCore::instance();
    IDocument* document = nullptr;

    if (core.queryInterface(IID_IDOCUMENT, reinterpret_cast<void**>(&document)) != ApplicationCore::Error::SUCCESS ||
        document == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Storage requires Document");
        return false;
    }

    static Storage storage(*document);
    return core.registerInterface(Yasha::IID_DOCUMENT_STORAGE, static_cast<Yasha::IDocumentStorage*>(&storage)) ==
               ApplicationCore::Error::SUCCESS &&
           core.registerInterface(
               Yasha::IID_SHAPE_SERIALIZER_REGISTRY, static_cast<Yasha::IShapeSerializerRegistry*>(&storage)
           ) == ApplicationCore::Error::SUCCESS;
}

} // namespace Yasha
