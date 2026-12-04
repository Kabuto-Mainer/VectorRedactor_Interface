#include "FileDialog.hpp"

#include "Core/ApplicationCore.hpp"
#include "Interfaces/Package.hpp"

#include <nfd.h>
#include <optional>
#include <string>
#include <vector>

namespace Kabuto
{

namespace FileDialog
{

namespace
{

std::vector<nfdu8filteritem_t> makeFilters(const std::vector<IFileDialog::Filter>& filters)
{
    std::vector<nfdu8filteritem_t> result;
    result.reserve(filters.size());

    for (const IFileDialog::Filter& filter : filters)
    {
        if (filter.extensions.empty())
        {
            ApplicationCore::log(ApplicationCore::LogLevel::WARNING,
                                 "FileDialog: skipping filter '%s' with empty extensions", filter.name.c_str());
            continue;
        }

        result.push_back(nfdu8filteritem_t{filter.name.c_str(), filter.extensions.c_str()});
    }

    return result;
}

std::optional<std::string> consumeResult(const char* operation, nfdresult_t result, nfdu8char_t* path)
{
    if (result == NFD_OKAY)
    {
        if (path == nullptr)
        {
            return std::nullopt;
        }

        std::string selected(path);
        NFD_FreePathU8(path);
        return selected;
    }

    if (result == NFD_ERROR)
    {
        const char* error = NFD_GetError();
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "FileDialog: %s dialog failed: %s", operation,
                             error != nullptr ? error : "unknown error");
    }

    return std::nullopt;
}

} // namespace

CFileDialog& CFileDialog::instance()
{
    static CFileDialog dialog;
    return dialog;
}

CFileDialog::CFileDialog() = default;

CFileDialog::~CFileDialog()
{
    NFD_Quit();
}

std::optional<std::string> CFileDialog::open(const Request& request)
{
    const std::vector<nfdu8filteritem_t> filters = makeFilters(request.filters);

    nfdopendialogu8args_t args{};
    args.filterList  = filters.empty() ? nullptr : filters.data();
    args.filterCount = static_cast<nfdfiltersize_t>(filters.size());
    args.defaultPath = request.default_path.empty() ? nullptr : request.default_path.c_str();
    args.title       = request.title.empty() ? nullptr : request.title.c_str();

    nfdu8char_t*      selected = nullptr;
    const nfdresult_t result   = NFD_OpenDialogU8_With(&selected, &args);

    return consumeResult("open", result, selected);
}

std::optional<std::string> CFileDialog::save(const Request& request)
{
    const std::vector<nfdu8filteritem_t> filters = makeFilters(request.filters);

    nfdsavedialogu8args_t args{};
    args.filterList  = filters.empty() ? nullptr : filters.data();
    args.filterCount = static_cast<nfdfiltersize_t>(filters.size());
    args.defaultPath = request.default_path.empty() ? nullptr : request.default_path.c_str();
    args.defaultName = request.default_name.empty() ? nullptr : request.default_name.c_str();
    args.title       = request.title.empty() ? nullptr : request.title.c_str();

    nfdu8char_t*      selected = nullptr;
    const nfdresult_t result   = NFD_SaveDialogU8_With(&selected, &args);

    return consumeResult("save", result, selected);
}

} // namespace FileDialog

} // namespace Kabuto

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    if (NFD_Init() != NFD_OKAY)
    {
        const char* error = NFD_GetError();
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "FileDialog: NFD initialization failed: %s",
                             error != nullptr ? error : "unknown error");
        return false;
    }

    Kabuto::IFileDialog& dialog = Kabuto::FileDialog::CFileDialog::instance();

    const ApplicationCore::Error error =
        ApplicationCore::instance().registerInterface(Kabuto::IID_FILE_DIALOG,
                                                      static_cast<void*>(static_cast<Kabuto::IFileDialog*>(&dialog)));
    if (error != ApplicationCore::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "FileDialog: failed to register IFileDialog: %s",
                             ApplicationCore::strError(error));
        NFD_Quit();
        return false;
    }

    ApplicationCore::log(ApplicationCore::LogLevel::OK, "FileDialog: registered IFileDialog");
    return true;
}
