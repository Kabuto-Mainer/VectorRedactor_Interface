#pragma once

#include "AComponent.hpp"

namespace Common::Components
{

class Polygon : public AComponent
{
public:
    constexpr static const AComponent::ID COID = 0xfff00b13f4d5531e;

    explicit Polygon(std::list<Vec2F> points = {});
    ~Polygon() override = default;

    Polygon(const Polygon&)            = delete;
    Polygon(Polygon&&)                 = delete;
    Polygon& operator=(const Polygon&) = delete;
    Polygon& operator=(Polygon&&)      = delete;

    /** USE ONLY LOCAL COORDINATES */

    const std::list<Vec2F>& points() const;

    std::size_t version() const;

    bool setPoints(const std::list<Vec2F>& points);
    bool movePoint(std::size_t logic_idx, const Vec2F& new_pos);

    template<typename ToGlobal>
    bool hitTest(const Vec2F& pos, float tolerance, ToGlobal to_global) const;

    BoxF axesAlignedBoundingBox(const Matrix3F& transform) const;

protected:
    std::list<Vec2F> points_;
    std::size_t      version_ = 0;
};

}
