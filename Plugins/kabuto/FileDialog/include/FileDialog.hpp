#pragma once

#include "export/IFileDialog.hpp"

#include <optional>
#include <string>

namespace Kabuto
{

namespace FileDialog
{

class CFileDialog final : public IFileDialog
{
public:
    CFileDialog(const CFileDialog&)            = delete;
    CFileDialog(CFileDialog&&)                 = delete;
    CFileDialog& operator=(const CFileDialog&) = delete;
    CFileDialog& operator=(CFileDialog&&)      = delete;

    static CFileDialog& instance();

    std::optional<std::string> open(const Request& request) override;
    std::optional<std::string> save(const Request& request) override;

private:
    CFileDialog();
    ~CFileDialog() override;
}; // class CFileDialog

} // namespace FileDialog

} // namespace Kabuto
