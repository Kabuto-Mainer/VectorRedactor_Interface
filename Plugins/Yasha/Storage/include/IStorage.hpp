#pragma once

#include "Interfaces/IDocument.hpp"

#include <functional>
#include <memory>
#include <string>

namespace Json
{

class Value;

} // namespace Json

namespace Yasha
{

inline constexpr IID IID_DOCUMENT_STORAGE          = 0x59'01'00;
inline constexpr IID IID_SHAPE_SERIALIZER_REGISTRY = 0x59'01'01;

class IDocumentStorage
{
public:
    virtual ~IDocumentStorage()                    = default;
    virtual bool loadFrom(const std::string& path) = 0;
    virtual bool saveTo(const std::string& path)   = 0;
};

class IShapeSerializerRegistry
{
public:
    using Loader = std::function<std::unique_ptr<IDocument::TShape>(const Json::Value&)>;
    using Saver  = std::function<bool(const IDocument::TShape&, Json::Value&)>;

    virtual ~IShapeSerializerRegistry()                                                                      = default;
    virtual bool registerShape(IDocument::TShape::TypeID type, std::string name, Loader loader, Saver saver) = 0;
};

} // namespace Yasha
