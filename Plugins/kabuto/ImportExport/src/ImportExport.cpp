#include "Common/IExport.hpp"
#include "Common/IImport.hpp"
#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDocument.hpp"
#include "Interfaces/Package.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Kabuto
{

namespace ImportExport
{

namespace
{

IDocument* queryDocument()
{
    IDocument* document = nullptr;

    if (ApplicationCore::instance().queryInterface(IID_IDOCUMENT, reinterpret_cast<void**>(&document)) !=
        ApplicationCore::Error::SUCCESS)
    {
        return nullptr;
    }

    return document;
}

class CExportVisitor final : public IDocument::Visitor
{
public:
    CExportVisitor(const std::unordered_map<IDocument::TShape::TypeID, Common::IExport::Exporter>& exporters,
                   std::ostream& stream) : exporters_(exporters), stream_(stream)
    {
    }

    bool visit(IDocument::TShape& shape) override
    {
        const auto found = exporters_.find(shape.tid());
        if (found == exporters_.end())
        {
            ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "No exporter is registered for shape IID %llu",
                                 static_cast<unsigned long long>(shape.tid()));
            return static_cast<bool>(stream_);
        }

        found->second(shape, stream_);
        return static_cast<bool>(stream_);
    }

    bool visit(const IDocument::TShape& shape) override
    {
        return visit(const_cast<IDocument::TShape&>(shape));
    }

private:
    const std::unordered_map<IDocument::TShape::TypeID, Common::IExport::Exporter>& exporters_;
    std::ostream&                                                                   stream_;
}; // class CExportVisitor

class CExporter final : public Common::IExport
{
public:
    bool add(Exporter exporter, const IDocument::TShape::TypeID id, const std::string& format) override
    {
        if (!exporter || format.empty())
        {
            return false;
        }

        exporters_[format].insert_or_assign(id, std::move(exporter));
        return true;
    }

    void exporter(const std::string& path, const std::string& format) override
    {
        if (!hasExporters(format))
        {
            ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "No exporter is registered for format '%s'",
                                 format.c_str());
            return;
        }

        std::ofstream file{path};
        if (!file.is_open())
        {
            ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Exporter can't open '%s' for writing",
                                 path.c_str());
            return;
        }

        exporter(file, format);
    }

    void exporter(std::ostream& stream, const std::string& format) override
    {
        const auto found = exporters_.find(format);
        if (found == exporters_.end() || found->second.empty())
        {
            ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "No exporter is registered for format '%s'",
                                 format.c_str());
            return;
        }

        IDocument* document = queryDocument();
        if (document == nullptr)
        {
            ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Exporter can't find the document");
            return;
        }

        if (format == "svg")
        {
            stream << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
            stream << "<svg xmlns=\"http://www.w3.org/2000/svg\">\n";
        }

        CExportVisitor visitor(found->second, stream);
        document->accept(visitor);

        if (format == "svg")
        {
            stream << "</svg>\n";
        }

        if (!stream)
        {
            ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Exporter failed to write format '%s'",
                                 format.c_str());
        }
    }

    static CExporter& instance()
    {
        /* Intentionally leaked: the map holds std::function objects registered by other plugins. */
        static CExporter* exporter = new CExporter();
        return *exporter;
    }

private:
    bool hasExporters(const std::string& format) const
    {
        const auto found = exporters_.find(format);
        return found != exporters_.end() && !found->second.empty();
    }

    std::unordered_map<std::string, std::unordered_map<IDocument::TShape::TypeID, Exporter>> exporters_;
}; // class CExporter

enum class NextElement
{
    SHAPE,
    SKIP,
    END,
    ERROR,
}; // enum class NextElement

NextElement nextElement(std::istream& stream)
{
    constexpr std::streamsize MAX_IGNORE = std::numeric_limits<std::streamsize>::max();

    while (true)
    {
        int symbol = stream.peek();

        while (symbol != std::char_traits<char>::eof() && std::isspace(static_cast<unsigned char>(symbol)) != 0)
        {
            stream.get();
            symbol = stream.peek();
        }

        if (symbol == std::char_traits<char>::eof())
        {
            return NextElement::END;
        }

        if (symbol != '<')
        {
            return NextElement::ERROR;
        }

        const std::streampos start = stream.tellg();
        if (start == std::streampos(-1))
        {
            return NextElement::ERROR;
        }

        stream.get();
        symbol = stream.peek();

        if (symbol == std::char_traits<char>::eof())
        {
            return NextElement::ERROR;
        }

        if (symbol == '?')
        {
            stream.ignore(MAX_IGNORE, '>');
            return NextElement::SKIP;
        }

        if (symbol == '!')
        {
            stream.get();

            /* Comments and doctypes are not shape elements: drop them up to the closing '>'. */
            stream.ignore(MAX_IGNORE, '>');
            return NextElement::SKIP;
        }

        if (symbol == '/')
        {
            stream.ignore(MAX_IGNORE, '>');
            return NextElement::SKIP;
        }

        std::string name;
        while (true)
        {
            symbol = stream.peek();
            if (symbol == std::char_traits<char>::eof())
            {
                return NextElement::ERROR;
            }

            if (std::isspace(static_cast<unsigned char>(symbol)) != 0 || symbol == '>' || symbol == '/')
            {
                break;
            }

            name += static_cast<char>(stream.get());
        }

        if (name.empty())
        {
            return NextElement::ERROR;
        }

        /* Namespace prefixes are not used by the editor, but accepting them is cheap. */
        const std::size_t colon = name.find(':');
        if (colon != std::string::npos)
        {
            name = name.substr(colon + 1);
        }

        /* Container elements are opened and closed independently; their children are parsed next. */
        if (name == "svg" || name == "g")
        {
            stream.ignore(MAX_IGNORE, '>');
            return NextElement::SKIP;
        }

        stream.clear();
        if (!stream.seekg(start))
        {
            return NextElement::ERROR;
        }

        return NextElement::SHAPE;
    }
}

std::string formatFromPath(const std::string& path)
{
    const std::size_t dot = path.find_last_of('.');
    if (dot == std::string::npos || dot + 1 >= path.size())
    {
        return "svg";
    }

    std::string format = path.substr(dot + 1);
    std::transform(format.begin(), format.end(), format.begin(),
                   [](unsigned char symbol) { return static_cast<char>(std::tolower(symbol)); });

    return format;
}

class CImporter final : public Common::IImport
{
public:
    bool add(Importer importer, const IDocument::TShape::TypeID id, const std::string& format) override
    {
        if (!importer || format.empty())
        {
            return false;
        }

        importers_[format].insert_or_assign(id, std::move(importer));
        return true;
    }

    void importFrom(const std::string& path) override
    {
        std::ifstream file{path};
        if (!file.is_open())
        {
            ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Importer can't open '%s' for reading",
                                 path.c_str());
            return;
        }

        const std::string format = formatFromPath(path);
        const auto        found  = importers_.find(format);

        if (found == importers_.end() || found->second.empty())
        {
            ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "No importer is registered for format '%s'",
                                 format.c_str());
            return;
        }

        std::vector<Importer> loaders;
        loaders.reserve(found->second.size());
        for (const auto& [id, importer] : found->second)
        {
            loaders.push_back(importer);
        }

        if (format == "svg")
        {
            importSvg(file, loaders);
            return;
        }

        IDocument* document = queryDocument();
        if (document == nullptr)
        {
            ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Importer can't find the document");
            return;
        }

        for (const Importer& loader : loaders)
        {
            std::ifstream attempt{path};
            if (!attempt.is_open())
            {
                continue;
            }

            std::optional<std::unique_ptr<IDocument::TShape>> shape = loader(attempt);
            if (shape)
            {
                document->addShape(std::move(*shape));
                return;
            }
        }

        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Importer failed to parse '%s'", path.c_str());
    }

    void import(std::ostream& /*stream*/, const std::string& /*format*/) override
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR,
                             "IImport::import(std::ostream&) is not usable; use importFrom instead");
    }

    static CImporter& instance()
    {
        static CImporter* importer = new CImporter();
        return *importer;
    }

private:
    bool importSvg(std::istream& stream, const std::vector<Importer>& loaders)
    {
        IDocument* document = queryDocument();
        if (document == nullptr)
        {
            ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "SVG importer can't find the document");
            return false;
        }

        std::vector<std::unique_ptr<IDocument::TShape>> imported;

        while (true)
        {
            const NextElement next = nextElement(stream);
            if (next == NextElement::END)
            {
                break;
            }

            if (next == NextElement::SKIP)
            {
                continue;
            }

            if (next == NextElement::ERROR)
            {
                ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Invalid SVG element while importing");
                return false;
            }

            std::unique_ptr<IDocument::TShape> shape;

            for (const Importer& loader : loaders)
            {
                std::optional<std::unique_ptr<IDocument::TShape>> loaded = loader(stream);
                if (loaded)
                {
                    shape = std::move(*loaded);
                    break;
                }
            }

            if (!shape)
            {
                ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "No SVG importer recognized the next element");
                return false;
            }

            imported.push_back(std::move(shape));
        }

        for (std::unique_ptr<IDocument::TShape>& shape : imported)
        {
            document->addShape(std::move(shape));
        }

        return true;
    }

    std::unordered_map<std::string, std::unordered_map<IDocument::TShape::TypeID, Importer>> importers_;
}; // class CImporter

} // namespace

} // namespace ImportExport

} // namespace Kabuto

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    ApplicationCore& core = ApplicationCore::instance();

    const ApplicationCore::Error export_error = core.registerInterface(
        Common::IID_EXPORT,
        static_cast<void*>(static_cast<Common::IExport*>(&Kabuto::ImportExport::CExporter::instance()))
    );

    const ApplicationCore::Error import_error = core.registerInterface(
        Common::IID_IMPORT,
        static_cast<void*>(static_cast<Common::IImport*>(&Kabuto::ImportExport::CImporter::instance()))
    );

    if (export_error != ApplicationCore::Error::SUCCESS || import_error != ApplicationCore::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Failed to register import/export: %s",
                             ApplicationCore::strError(export_error != ApplicationCore::Error::SUCCESS ? export_error :
                                                                                                         import_error));
        return false;
    }

    return true;
}
