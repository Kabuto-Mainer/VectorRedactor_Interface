#pragma once

#include "Interfaces/IDocument.hpp"

#include <functional>
#include <ostream>

namespace Common
{

constexpr static const IID IID_IMPORT = 0xFF'FC'FE'30'66'03'53'99;

class IImport
{
public:
    using Importer = std::function<std::optional<std::unique_ptr<IDocument::TShape>>(std::istream&)>;

    virtual bool add(Importer importer, const IDocument::TShape::TypeID id, const std::string& format) = 0;
    virtual void importFrom(const std::string& path)                                                   = 0;
    virtual void import(std::ostream& stream, const std::string& format)                               = 0;
}; // class IImport

} // namespace Common
