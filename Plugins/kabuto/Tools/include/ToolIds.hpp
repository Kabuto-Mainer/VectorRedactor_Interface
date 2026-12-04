#pragma once

#include "AddPolygonTool.hpp"
#include "AddShapeTool.hpp"
#include "BezierTool.hpp"
#include "CameraTool.hpp"
#include "DeleteShapeTool.hpp"
#include "EditPolygonTool.hpp"
#include "EllipseTool.hpp"
#include "EraserTool.hpp"
#include "Interfaces/IToolManager.hpp"
#include "LineTool.hpp"
#include "PenTool.hpp"
#include "RectTool.hpp"
#include "SelectTool.hpp"
#include "SetColorTool.hpp"
#include "TextTool.hpp"

namespace Kabuto
{

namespace Tools
{

constexpr IToolManager::ATool::ID ADD_POLYGON_TOOL_ID  = AddPolygonTool::ID;
constexpr IToolManager::ATool::ID ADD_SHAPE_TOOL_ID    = AddShapeTool::ID;
constexpr IToolManager::ATool::ID BEZIER_TOOL_ID       = BezierTool::ID;
constexpr IToolManager::ATool::ID CAMERA_TOOL_ID       = CameraTool::ID;
constexpr IToolManager::ATool::ID DELETE_SHAPE_TOOL_ID = DeleteShapeTool::ID;
constexpr IToolManager::ATool::ID EDIT_POLYGON_TOOL_ID = EditPolygonTool::ID;
constexpr IToolManager::ATool::ID ELLIPSE_TOOL_ID      = EllipseTool::ID;
constexpr IToolManager::ATool::ID ERASER_TOOL_ID       = EraserTool::ID;
constexpr IToolManager::ATool::ID LINE_TOOL_ID         = LineTool::ID;
constexpr IToolManager::ATool::ID PEN_TOOL_ID          = PenTool::ID;
constexpr IToolManager::ATool::ID RECT_TOOL_ID         = RectTool::ID;
constexpr IToolManager::ATool::ID SELECT_TOOL_ID       = SelectTool::ID;
constexpr IToolManager::ATool::ID SET_COLOR_TOOL_ID    = SetColorTool::ID;
constexpr IToolManager::ATool::ID TEXT_TOOL_ID         = TextTool::ID;

}; // namespace Tools

}; // namespace Kabuto
