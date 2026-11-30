#include "Core/ApplicationCore.hpp"
#include "IStorage.hpp"
#include "Interfaces/IDocument.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/IToolBar.hpp"
#include "Interfaces/IToolManager.hpp"
#include "Interfaces/Package.hpp"
#include "QueryInterface.hpp"
#include "RectangleShape.hpp"
#include "RectangleTool.hpp"
#include "ToolBarIID.hpp"

#include <cmath>
#include <json/json.h>
#include <memory>

namespace
{

bool readNumber(const Json::Value& item, const char* key, float& value)
{
    if (!item.isMember(key) || !item[key].isNumeric())
    {
        return false;
    }
    value = item[key].asFloat();
    return std::isfinite(value);
}

std::unique_ptr<IDocument::TShape> loadShape(const Json::Value& item)
{
    float       x{}, y{}, scale_x{}, scale_y{}, rotation{};
    const auto& color_value = item["color"];
    if (!readNumber(item, "x", x) ||
        !readNumber(item, "y", y) ||
        !readNumber(item, "scale_x", scale_x) ||
        !readNumber(item, "scale_y", scale_y) ||
        !readNumber(item, "rotation", rotation) ||
        !color_value.isArray() ||
        color_value.size() != 4)
    {
        return nullptr;
    }

    unsigned char channels[4]{};
    for (Json::ArrayIndex i = 0; i < 4; ++i)
    {
        if (!color_value[i].isIntegral() || color_value[i].asDouble() < 0 || color_value[i].asDouble() > 255)
        {
            return nullptr;
        }
        channels[i] = static_cast<unsigned char>(color_value[i].asInt());
    }

    auto shape = std::make_unique<Yasha::Tools::RectangleShape>(Vec2F{2.0F, 2.0F});
    shape->setColor({channels[0], channels[1], channels[2], channels[3]});
    shape->setScaling(Vec2F{scale_x, scale_y});
    shape->setRotation(rotation);
    shape->setTranslation(Vec2F{x, y});
    return shape;
}

bool saveShape(const IDocument::TShape& source, Json::Value& item)
{
    if (source.tid() != Yasha::Tools::RectangleShape::TYPE_ID)
    {
        return false;
    }
    const auto& shape = static_cast<const Yasha::Tools::RectangleShape&>(source);
    const auto  color = shape.color();
    item["x"]         = shape.translation().x();
    item["y"]         = shape.translation().y();
    item["scale_x"]   = shape.scaling().x();
    item["scale_y"]   = shape.scaling().y();
    item["rotation"]  = shape.rotation();
    item["color"]     = Json::arrayValue;
    item["color"].append(color.r);
    item["color"].append(color.g);
    item["color"].append(color.b);
    item["color"].append(color.a);
    return true;
}

class ToolRegistration final
{
public:
    ~ToolRegistration()
    {
        if (manager_ != nullptr)
        {
            manager_->removeTool(Yasha::Tools::RECTANGLE_TOOL_ID);
        }
    }

    void setManager(IToolManager* manager)
    {
        manager_ = manager;
    }

private:
    IToolManager* manager_ = nullptr;
};

ToolRegistration& registration()
{
    static ToolRegistration guard;
    return guard;
}

} // namespace

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    auto* document = queryInterface<IDocument>(IID_IDOCUMENT);
    auto* manager  = queryInterface<IToolManager>(IID_TOOL_MANAGER);
    auto* toolbar  = queryInterface<IToolBar>(IID_TOOL_BAR);
    auto* renderer = queryInterface<IRenderer>(IID_RENDERER);
    auto* registry = queryInterface<Yasha::IShapeSerializerRegistry>(Yasha::IID_SHAPE_SERIALIZER_REGISTRY);

    if (document == nullptr || manager == nullptr || toolbar == nullptr || renderer == nullptr || registry == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL,
                             "Rectangle tool requires Document, Storage, ToolManager, ToolBar and Render");
        return false;
    }

    const auto texture = renderer->loadTexture("RectangleTool/assets/rectangle.png");

    if (!texture)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Rectangle tool icon could not be loaded");
        return false;
    }

    auto tool = std::make_unique<Yasha::Tools::RectangleTool>(*document);

    if (manager->addTool(std::move(tool)) != IToolManager::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Rectangle tool could not be registered");
        return false;
    }

    registration().setManager(manager);

    if (manager->setActiveTool(Yasha::Tools::RECTANGLE_TOOL_ID) != IToolManager::Error::SUCCESS)
    {
        manager->removeTool(Yasha::Tools::RECTANGLE_TOOL_ID);
        registration().setManager(nullptr);
        return false;
    }

    toolbar->addTool(Yasha::Tools::RECTANGLE_TOOL_ID, *texture);
    if (!registry->registerShape(Yasha::Tools::RectangleShape::TYPE_ID, "rectangle", loadShape, saveShape))
    {
        toolbar->removeTool(Yasha::Tools::RECTANGLE_TOOL_ID);
        manager->removeTool(Yasha::Tools::RECTANGLE_TOOL_ID);
        registration().setManager(nullptr);
        return false;
    }
    return true;
}
