#pragma once

#include "Interfaces/IDocument.hpp"

#include <functional>
#include <ostream>

namespace Common
{

constexpr static const IID IID_EXPORT = 0xFF'FC'FE'30'66'51'68'D5;

class IExport
{
public:
    using Exporter = std::function<void(IDocument::TShape&, std::ostream&)>;

    virtual bool add(Exporter exporter, const IDocument::TShape::TypeID id, const std::string& format) = 0;
    virtual void exporter(const std::string& path, const std::string& format)                          = 0;
    virtual void exporter(std::ostream& stream, const std::string& format)                             = 0;
}; // class IExport

} // namespace Common
