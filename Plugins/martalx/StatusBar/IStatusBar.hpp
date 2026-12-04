#pragma once

#include "Interfaces/IID.hpp"

#include <string>

inline constexpr IID IID_STATUS_BAR = 846;

class IStatusBar
{
public:
    enum class Status
    {
        INFO,
        WARNING,
        ERROR,
    };

    virtual void print(Status status, const std::string& str) = 0;
    virtual void clear()                                      = 0;
};
