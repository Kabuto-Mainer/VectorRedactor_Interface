#pragma once
#include "ATool.hpp"

namespace MartAlx::Tools
{

inline constexpr ATool::ID ID_PIPETTE = 80;

class Pipette final : public ATool
{
	public:
		ID id() const override;
		bool processEvent(const IInputPump::Event& event) override;

		void enable() override;
		void disable() override;
};

}

