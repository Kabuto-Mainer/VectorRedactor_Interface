#include "Core/ApplicationCore.hpp"
#include "Interfaces/Package.hpp"
#include "Palette.hpp"

#include <cmath>
#include <fstream>
#include <json/json.h>
#include <string>
#include <utility>
#include <vector>

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    constexpr const char* config_path = "Palette/config.json";
    std::ifstream         config_file(config_path);
    if (!config_file)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Cannot open %s", config_path);
        return false;
    }
    Json::Value             config;
    Json::CharReaderBuilder reader;
    std::string             errors;
    if (!Json::parseFromStream(reader, config_file, &config, &errors))
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Invalid %s: %s", config_path, errors.c_str());
        return false;
    }
    if (!config.isObject())
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Invalid %s: expected an object", config_path);
        return false;
    }

    const auto& position = config["position"];
    if (!position.isObject() ||
        !position["x"].isNumeric() ||
        !position["y"].isNumeric() ||
        !std::isfinite(position["x"].asFloat()) ||
        !std::isfinite(position["y"].asFloat()))
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Invalid position in %s", config_path);
        return false;
    }

    const auto& color_values = config["colors"];
    if (!color_values.isArray() || color_values.empty())
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Invalid colors in %s", config_path);
        return false;
    }
    std::vector<IRenderer::Color> colors;
    colors.reserve(color_values.size());
    for (const auto& value : color_values)
    {
        if (!value.isArray() || value.size() != 4)
        {
            ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Invalid color in %s", config_path);
            return false;
        }
        unsigned char channels[4]{};
        for (Json::ArrayIndex i = 0; i < 4; ++i)
        {
            if (!value[i].isIntegral() || value[i].asDouble() < 0 || value[i].asDouble() > 255)
            {
                ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Invalid color in %s", config_path);
                return false;
            }
            channels[i] = static_cast<unsigned char>(value[i].asInt());
        }
        colors.push_back({channels[0], channels[1], channels[2], channels[3]});
    }

    const auto error =
        Yasha::initializePalette(Vec2F{position["x"].asFloat(), position["y"].asFloat()}, std::move(colors));
    if (error != ApplicationCore::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Palette initialization failed: %s",
                             ApplicationCore::strError(error));
        return false;
    }
    return true;
}
