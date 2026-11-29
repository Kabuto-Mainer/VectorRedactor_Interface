#pragma once

#include "export/IJSON.hpp"

namespace Kabuto
{

namespace JSON
{

class CJSON final : public IJSON
{
public:
    CJSON(const CJSON&)            = delete;
    CJSON(CJSON&&)                 = delete;
    CJSON& operator=(const CJSON&) = delete;
    CJSON& operator=(CJSON&&)      = delete;

    static CJSON& instance();

    std::optional<Value> parse(const std::string& path) const override;

private:
    CJSON();
    ~CJSON() override = default;
}; // class CJSON

} // namespace JSON

} // namespace Kabuto
