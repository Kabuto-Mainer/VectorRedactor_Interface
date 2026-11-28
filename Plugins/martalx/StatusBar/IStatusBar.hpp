#pragma once

#include "Interfaces/IID.hpp"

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

		virtual Status status() const = 0;
		virtual void setStatus(Status status) = 0;

		virtual void print(Status status, const char *fmt, ...) = 0;
		virtual void clear() = 0;
};

