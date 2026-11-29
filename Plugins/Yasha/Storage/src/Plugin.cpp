#include "Interfaces/Package.hpp"
#include "Storage.hpp"

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    return Yasha::initializeStorage();
}
