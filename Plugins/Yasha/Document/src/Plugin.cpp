#if 0
    #include "Document.hpp"
    #include "Interfaces/IDocument.hpp"
    #include "Interfaces/IID.hpp"
    #include "Interfaces/Package.hpp"
    #include "QueryInterface.hpp"
    #include "SDK/Core/ApplicationCore.hpp"

extern "C" bool INIT_PACKAGE_FUNC_NAME() {
  // auto document = queryInterface<IDocument>(IID_IDOCUMENT);
    auto document = std::make_unique<Yasha::Document>;
    ApplicationCore::instance().registerInterface(IID_IDOCUMENT, document);
}
#endif
