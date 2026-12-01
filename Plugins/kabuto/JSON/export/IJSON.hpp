#pragma once

#include "Interfaces/IID.hpp"

#include <cstddef>
#include <json/json.h>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// ==========================================================================================================================================================
// KABUTO
// ==========================================================================================================================================================

namespace Kabuto
{

constexpr static const IID IID_JSON = 0xA1'DC'FE'30'64'34'4C'9F;

// ==========================================================================================================================================================
// IJSON
// ==========================================================================================================================================================

class IJSON
{
public:
    IJSON()          = default;
    virtual ~IJSON() = default;

    IJSON(const IJSON&)            = delete;
    IJSON(IJSON&&)                 = delete;
    IJSON& operator=(const IJSON&) = delete;
    IJSON& operator=(IJSON&&)      = delete;

    enum class TypeValue;

    template<TypeValue T>
    class TypedValue;
    class Value;

    virtual std::optional<Value> parse(const std::string& path) const = 0;
}; // class IJSON

// ==========================================================================================================================================================
// CLASSES
// ==========================================================================================================================================================

enum class IJSON::TypeValue
{
    BOOL,
    INT,
    FLOAT,
    DOUBLE,
    STRING,
    OBJECT,
    ARRAY,
}; // enum class TypeValue

class IJSON::Value
{
public:
    Value() = default;
    explicit Value(Json::Value node);

    template<TypeValue T, typename... Path>
    std::optional<TypedValue<T>> get(const Path&... path) const;

    size_t                   size() const;
    std::optional<Value>     operator[](size_t index) const;
    std::vector<std::string> memberNames() const;

private:
    Json::Value node_;
}; // class Value

// ==========================================================================================================================================================
// SOME OF IMPLEMENTATION
// ==========================================================================================================================================================

// ==========================================================================================================================================================
// DETAIL
// ==========================================================================================================================================================

namespace detail
{

inline const Json::Value* resolveNode(const Json::Value& node)
{
    return &node;
}

inline const Json::Value* resolveNode(const Json::Value& node, const std::string& key)
{
    if (!node.isObject())
    {
        return nullptr;
    }

    const Json::Value& child = node[key];
    return child.isNull() ? nullptr : &child;
}

inline const Json::Value* resolveNode(const Json::Value& node, const char* key)
{
    if (!node.isObject())
    {
        return nullptr;
    }

    const Json::Value& child = node[key];
    return child.isNull() ? nullptr : &child;
}

inline const Json::Value* resolveNode(const Json::Value& node, std::string_view key)
{
    return resolveNode(node, std::string(key));
}

inline const Json::Value* resolveNode(const Json::Value& node, size_t index)
{
    if (!node.isArray() || index >= node.size())
    {
        return nullptr;
    }

    return &node[static_cast<Json::Value::ArrayIndex>(index)];
}

inline const Json::Value* resolveNode(const Json::Value& node, int index)
{
    if (index < 0)
    {
        return nullptr;
    }

    return resolveNode(node, static_cast<size_t>(index));
}

template<typename First, typename... Rest>
const Json::Value* resolveNode(const Json::Value& node, const First& first, const Rest&... rest)
{
    const Json::Value* next = resolveNode(node, first);
    if (next == nullptr)
    {
        return nullptr;
    }

    return resolveNode(*next, rest...);
}

template<IJSON::TypeValue T>
bool isConvertible(const Json::Value& node)
{
    if constexpr (T == IJSON::TypeValue::BOOL)
    {
        return node.isBool();
    }
    else if constexpr (T == IJSON::TypeValue::INT)
    {
        return node.isInt() || node.isUInt();
    }
    else if constexpr (T == IJSON::TypeValue::FLOAT || T == IJSON::TypeValue::DOUBLE)
    {
        return node.isNumeric();
    }
    else if constexpr (T == IJSON::TypeValue::STRING)
    {
        return node.isString();
    }
    else if constexpr (T == IJSON::TypeValue::OBJECT)
    {
        return node.isObject();
    }
    else
    {
        return node.isArray();
    }
}

} // namespace detail

// ==========================================================================================================================================================
// VALUES
// ==========================================================================================================================================================

template<>
class IJSON::TypedValue<IJSON::TypeValue::BOOL>
{
public:
    explicit TypedValue(const Json::Value& node) : node_(node)
    {
    }
    bool getValue() const
    {
        return node_.asBool();
    }

private:
    Json::Value node_;
}; // class TypedValue<BOOL>

template<>
class IJSON::TypedValue<IJSON::TypeValue::INT>
{
public:
    explicit TypedValue(const Json::Value& node) : node_(node)
    {
    }
    int getValue() const
    {
        return node_.asInt();
    }

private:
    Json::Value node_;
}; // class TypedValue<INT>

template<>
class IJSON::TypedValue<IJSON::TypeValue::FLOAT>
{
public:
    explicit TypedValue(const Json::Value& node) : node_(node)
    {
    }
    float getValue() const
    {
        return node_.asFloat();
    }

private:
    Json::Value node_;
}; // class TypedValue<FLOAT>

template<>
class IJSON::TypedValue<IJSON::TypeValue::DOUBLE>
{
public:
    explicit TypedValue(const Json::Value& node) : node_(node)
    {
    }
    double getValue() const
    {
        return node_.asDouble();
    }

private:
    Json::Value node_;
}; // class TypedValue<DOUBLE>

template<>
class IJSON::TypedValue<IJSON::TypeValue::STRING>
{
public:
    explicit TypedValue(const Json::Value& node) : node_(node)
    {
    }
    std::string getValue() const
    {
        return node_.asString();
    }

private:
    Json::Value node_;
}; // class TypedValue<STRING>

template<>
class IJSON::TypedValue<IJSON::TypeValue::OBJECT>
{
public:
    explicit TypedValue(const Json::Value& node) : node_(node)
    {
    }
    IJSON::Value getValue() const
    {
        return IJSON::Value(node_);
    }

private:
    Json::Value node_;
}; // class TypedValue<OBJECT>

template<>
class IJSON::TypedValue<IJSON::TypeValue::ARRAY>
{
public:
    explicit TypedValue(const Json::Value& node) : node_(node)
    {
    }
    IJSON::Value getValue() const
    {
        return IJSON::Value(node_);
    }

private:
    Json::Value node_;
}; // class TypedValue<ARRAY>

// ==========================================================================================================================================================
// IMPLEMENTATION
// ==========================================================================================================================================================

inline IJSON::Value::Value(Json::Value node) : node_(std::move(node))
{
}

template<IJSON::TypeValue T, typename... Path>
std::optional<IJSON::TypedValue<T>> IJSON::Value::get(const Path&... path) const
{
    const Json::Value* node = detail::resolveNode(node_, path...);
    if (node == nullptr || !detail::isConvertible<T>(*node))
    {
        return std::nullopt;
    }

    return IJSON::TypedValue<T>(*node);
}

inline size_t IJSON::Value::size() const
{
    return static_cast<size_t>(node_.size());
}

inline std::optional<IJSON::Value> IJSON::Value::operator[](size_t index) const
{
    if (!node_.isArray() || index >= node_.size())
    {
        return std::nullopt;
    }

    return IJSON::Value(node_[static_cast<Json::Value::ArrayIndex>(index)]);
}

inline std::vector<std::string> IJSON::Value::memberNames() const
{
    return node_.isObject() ? node_.getMemberNames() : std::vector<std::string>{};
}

} // namespace Kabuto
