#include "Storage.hpp"

#include "Interfaces/Package.hpp"

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    return Yasha::initializeStorage();
}
