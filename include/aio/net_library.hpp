#pragma once
#include <string>

namespace aio
{
    class NetLibraryManager
    {
    public:
        static NetLibraryManager& GetInstance();

    public:
        std::string GetCurrentServerUrl() const;
        std::string GetCurrentServerUrlPathSafe() const;
    };
}