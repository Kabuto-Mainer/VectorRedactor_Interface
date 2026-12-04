#pragma once

#include "Interfaces/IID.hpp"
#include "Utils/Vec2F.hpp"

namespace Kabuto
{

constexpr static const IID IID_ICAMERA = 01232134132;

class ICamera
{
public:
    static constexpr float MIN_SCALE = 0.05F;
    static constexpr float MAX_SCALE = 20.0F;

    ICamera()          = default;
    virtual ~ICamera() = default;

    ICamera(const ICamera&)            = delete;
    ICamera(ICamera&&)                 = delete;
    ICamera& operator=(const ICamera&) = delete;
    ICamera& operator=(ICamera&&)      = delete;

    /**
     * Adds the same scale increment to both axes.
     * The resulting scale is kept within [MIN_SCALE, MAX_SCALE].
     */
    virtual void addScale(float scale) = 0;
    /**
     * Same as addScale(), but the global point anchor stays in place,
     * which allows zooming around the cursor.
     */
    virtual void addScaleAt(float scale, const Vec2F& anchor) = 0;
    /**
     * Shifts the view by the given offset in global coordinates.
     */
    virtual void addShift(const Vec2F& shift) = 0;
    /**
     * Restores the default view: scale 1, no shift and no rotation.
     */
    virtual void reset() = 0;
    /**
     * Converts a global (screen) position to document coordinates.
     */
    virtual Vec2F mapGlobalToLocal(const Vec2F& pos) const = 0;
    /**
     * Converts a document position to a global (screen) position.
     *
     * The mapping includes the document view offset, so it is the exact inverse
     * of mapGlobalToLocal() and matches the transform used when shapes render.
     */
    virtual Vec2F mapLocalToGlobal(const Vec2F& pos) const = 0;
    /**
     * Sets an absolute uniform scale while keeping the global point anchor
     * in place. The resulting scale is kept within [MIN_SCALE, MAX_SCALE].
     */
    virtual void setScale(float scale, const Vec2F& anchor) = 0;
    /**
     * Sets an absolute view shift in global coordinates.
     */
    virtual void setShift(const Vec2F& shift) = 0;
    /**
     * Current scale of the view.
     */
    virtual Vec2F scale() const = 0;
    /**
     * Current shift of the view in global coordinates.
     */
    virtual Vec2F shift() const = 0;
}; // class ICamera

} // namespace Kabuto
