#pragma once

#include "IStatusBar.hpp"
#include "Utils/TObject.hpp"

namespace MartAlx
{

class StatusBar final : public IStatusBar
{
	private:
		StatusBar();

		Status status_ = Status::INFO;
		TObject::ID status_bar_id_;

	public:
		StatusBar(const StatusBar &) = delete;
		StatusBar(StatusBar &&) = delete;
		StatusBar &operator=(const StatusBar &) = delete;
		StatusBar &operator=(StatusBar &&) = delete;

		static StatusBar &instance();

		Status status() const override;
		void setStatus(Status status) override;

		void print(Status status, const char *fmt, ...) override;
		void clear() override;
};

}
