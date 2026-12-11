#pragma once

#include "Interfaces/IID.hpp"

#include <optional>
#include <string>
#include <vector>

namespace Kabuto
{

constexpr static const IID IID_FILE_DIALOG = 0xFF'FC'FE'30'67'55'0F'2A;

class IFileDialog
{
public:
    struct Filter
    {
        /* Название фильтра расширений */
        std::string name;

        /* Список форматов без точки в начале через запятую */
        std::string extensions;
    }; // struct Filter

    struct Request
    {
        std::vector<Filter> filters;
        std::string         title;

        /* Папка по умолчанию */
        std::string default_path;

        /* Название файла по умолчанию (только для save()) */
        std::string default_name;
    }; // struct Request

    IFileDialog()          = default;
    virtual ~IFileDialog() = default;

    IFileDialog(const IFileDialog&)            = delete;
    IFileDialog(IFileDialog&&)                 = delete;
    IFileDialog& operator=(const IFileDialog&) = delete;
    IFileDialog& operator=(IFileDialog&&)      = delete;

    virtual std::optional<std::string> open(const Request& request) = 0;
    virtual std::optional<std::string> save(const Request& request) = 0;
}; // class IFileDialog

} // namespace Kabuto
