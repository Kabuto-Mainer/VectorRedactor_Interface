#pragma once

#include "Interfaces/IDocument.hpp"

#include <iosfwd>
#include <memory>
#include <optional>

namespace Kabuto
{

namespace Shapes
{

class RectangleShape;
class EllipseShape;
class PolygonShape;
class LineShape;
class BezierShape;
class PenStrokeShape;
class TextShape;
class ImageShape;

} // namespace Shapes

namespace SVG
{

/**
 * Per-shape SVG serialization.
 *
 * Each load function consumes exactly one SVG element. If the element does not
 * belong to the shape (wrong tag or data-kabuto-type), or if its contents are
 * malformed, the function restores the stream position and returns std::nullopt.
 * On success it returns the created shape and leaves the stream positioned after
 * the element.
 */

void save(const Shapes::RectangleShape& shape, std::ostream& stream);
void save(const Shapes::EllipseShape& shape, std::ostream& stream);
void save(const Shapes::PolygonShape& shape, std::ostream& stream);
void save(const Shapes::LineShape& shape, std::ostream& stream);
void save(const Shapes::BezierShape& shape, std::ostream& stream);
void save(const Shapes::PenStrokeShape& shape, std::ostream& stream);
void save(const Shapes::TextShape& shape, std::ostream& stream);
void save(const Shapes::ImageShape& shape, std::ostream& stream);

std::optional<std::unique_ptr<IDocument::TShape>> loadRectangle(std::istream& stream);
std::optional<std::unique_ptr<IDocument::TShape>> loadEllipse(std::istream& stream);
std::optional<std::unique_ptr<IDocument::TShape>> loadPolygon(std::istream& stream);
std::optional<std::unique_ptr<IDocument::TShape>> loadLine(std::istream& stream);
std::optional<std::unique_ptr<IDocument::TShape>> loadBezier(std::istream& stream);
std::optional<std::unique_ptr<IDocument::TShape>> loadPenStroke(std::istream& stream);
std::optional<std::unique_ptr<IDocument::TShape>> loadText(std::istream& stream);
std::optional<std::unique_ptr<IDocument::TShape>> loadImage(std::istream& stream);

} // namespace SVG

} // namespace Kabuto
