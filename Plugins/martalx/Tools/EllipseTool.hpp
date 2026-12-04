#pragma once

#include "ATool.hpp"
#include "Interfaces/IInputPump.hpp"

namespace MartAlx::Tools
{

inline constexpr ATool::ID ID_ELLIPSE = 1;

class Ellipse final : public ATool
{
private:
    inline static const Vec2F INITIAL_SIZE = {100.0F, 100.0F};

public:
    ID   id() const override;
    bool processEvent(const IInputPump::Event& event) override;

    void enable() override;
    void disable() override;
};

} // namespace MartAlx::Tools
