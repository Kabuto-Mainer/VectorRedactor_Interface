#include "include/JSON.hpp"

#include "Core/ApplicationCore.hpp"
#include "Interfaces/Package.hpp"

#include <fstream>
#include <string>
#include <utility>

namespace Kabuto
{

namespace JSON
{

CJSON::CJSON() = default;

std::optional<IJSON::Value> CJSON::parse(const std::string& path) const
{
    std::ifstream file(path);
    if (!file.is_open())
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "JSON plugin: can't open file '%s'", path.c_str());
        return std::nullopt;
    }

    Json::CharReaderBuilder builder;
    Json::Value             root;
    std::string             errors;

    if (!Json::parseFromStream(builder, file, &root, &errors))
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "JSON plugin: can't parse file '%s' (%s)",
                             path.c_str(), errors.c_str());
        return std::nullopt;
    }

    return IJSON::Value(std::move(root));
}

CJSON& CJSON::instance()
{
    static CJSON json;
    return json;
}

} // namespace JSON

} // namespace Kabuto

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    ApplicationCore& core = ApplicationCore::instance();

    const ApplicationCore::Error error =
        core.registerInterface(Kabuto::IID_JSON,
                               static_cast<void*>(static_cast<Kabuto::IJSON*>(&Kabuto::JSON::CJSON::instance())));

    if (error != ApplicationCore::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Failed to register IJSON: %s",
                             ApplicationCore::strError(error));
        return false;
    }

    return true;
}
