#pragma once

#include "Interfaces/IRenderer.hpp"

#include <string>
#include <unordered_map>
#include <vector>

namespace Kabuto
{

namespace Tools
{

struct OverlaySettings
{
    float            handle_radius  = 5.0F;
    IRenderer::Color handle_color   = {42U, 202U, 236U, 255U};
    IRenderer::Color selected_color = {255U, 145U, 0U, 255U};
};

struct AddShapeSettings
{
    float min_drag_size    = 2.0F;
    float menu_item_width  = 140.0F;
    float menu_item_height = 28.0F;
};

struct AddPolygonSettings
{
    float close_distance        = 12.0F;
    float duplicate_distance    = 1.0F;
    float double_click_distance = 8.0F;
    float double_click_seconds  = 0.35F;
};

struct EditPolygonSettings
{
    float vertex_pick_radius    = 10.0F;
    float edge_pick_radius      = 8.0F;
    float double_click_distance = 8.0F;
    float double_click_seconds  = 0.35F;
};

struct CameraSettings
{
    float zoom_step       = 0.1F;
    float pan_step        = 50.0F;
    float fast_pan_factor = 4.0F;
};

struct ShapeDragSettings
{
    float min_drag_size = 4.0F;
};

struct LineSettings
{
    float min_length = 3.0F;
};

struct BezierSettings
{
    float close_snap_radius = 8.0F;
    float node_half_size    = 4.0F;
};

struct PenSettings
{
    float min_point_distance = 3.0F;
};

struct TextSettings
{
    std::vector<std::string> fonts;
    int                      font_size         = 28;
    float                    padding           = 4.0F;
    float                    line_spacing      = 1.2F;
    float                    char_width_factor = 0.6F;
    float                    min_width         = 32.0F;
    float                    min_height        = 36.0F;
};

struct ImageSettings
{
    float min_drag_size = 4.0F;
};

struct EraserSettings
{
    float default_radius = 14.0F;
    float min_radius     = 4.0F;
    float max_radius     = 80.0F;
    float radius_step    = 3.0F;
};

struct SelectSettings
{
    float handle_half_size   = 4.5F;
    float rotate_handle_dist = 26.0F;
    float min_shape_size     = 4.0F;
    float min_marquee_size   = 2.0F;
};

struct ShapeOptionConfig
{
    std::string type;
    std::string label;
    std::string icon;
};

struct ToolsConfig
{
    std::string active_tool;

    AddShapeSettings    add_shape;
    AddPolygonSettings  add_polygon;
    EditPolygonSettings edit_polygon;
    CameraSettings      camera;
    ShapeDragSettings   shape_drag;
    LineSettings        line;
    BezierSettings      bezier;
    PenSettings         pen;
    TextSettings        text;
    ImageSettings       image;
    EraserSettings      eraser;
    SelectSettings      select;
    OverlaySettings     overlay;

    std::unordered_map<std::string, std::string> icons;
    std::vector<std::string>                     toolbar;
    std::vector<ShapeOptionConfig>               shapes;
};

}; // namespace Tools

}; // namespace Kabuto
