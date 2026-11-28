#pragma once

#include "Interfaces/IDocument.hpp"
#include "Interfaces/IID.hpp"

#include <functional>
#include <istream>
#include <memory>

namespace Common
{

constexpr static const IID IID_ISHAPE_FACTORY = 0xFF'FC'FE'30'67'1C'1E'5D;

class IShapeFactory
{
public:
    using Loader = std::function<std::unique_ptr<IDocument::TShape>(std::istream&)>;
    using Saver  = std::function<void(IDocument::TShape&, std::ostream&)>;

    virtual bool loadOWN(const std::string& path) const                                     = 0;
    virtual bool saveOWN(const std::string& path) const                                     = 0;
    virtual void registryOWN(IDocument::TShape::TypeID type_id, Loader loader, Saver saver) = 0;

    virtual bool loadSVG(const std::string& path) const                                     = 0;
    virtual bool saveSVG(const std::string& path) const                                     = 0;
    virtual void registrySVG(IDocument::TShape::TypeID type_id, Loader loader, Saver saver) = 0;

}; // class IShapeFactory

} // namespace Common
