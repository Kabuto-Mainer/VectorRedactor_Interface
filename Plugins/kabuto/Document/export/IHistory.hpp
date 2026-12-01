#pragma once

#include "Interfaces/IID.hpp"

namespace Kabuto
{

constexpr IID IID_HISTORY = 0xA1'DC'FE'30'66'46'C8'5E;

class IHistory
{
public:
    IHistory()          = default;
    virtual ~IHistory() = default;

    IHistory(const IHistory&)            = delete;
    IHistory(IHistory&&)                 = delete;
    IHistory& operator=(const IHistory&) = delete;
    IHistory& operator=(IHistory&&)      = delete;

    virtual void commit() = 0;
    virtual void undo()   = 0;
    virtual void redo()   = 0;
}; // class IHistory

} // namespace Kabuto
