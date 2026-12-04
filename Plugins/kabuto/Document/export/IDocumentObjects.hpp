#pragma once

#include "Interfaces/IID.hpp"
#include "Utils/TObject.hpp"

#include <memory>

namespace Kabuto
{

constexpr static const IID IID_DOCUMENT_OBJECTS = 0xA1'DC'FE'30'65'5D'7A'42;

class IDocumentObjects
{
public:
    IDocumentObjects()          = default;
    virtual ~IDocumentObjects() = default;

    IDocumentObjects(const IDocumentObjects&)            = delete;
    IDocumentObjects(IDocumentObjects&&)                 = delete;
    IDocumentObjects& operator=(const IDocumentObjects&) = delete;
    IDocumentObjects& operator=(IDocumentObjects&&)      = delete;

    virtual bool addObject(std::unique_ptr<TObject> object) = 0;
    virtual void removeObject(TObject::ID object_id)        = 0;
};

}; // namespace Kabuto
