#include <aio/net_library.hpp>
#include <aio/fx/defs.hpp>

#include <blackbase/pattern/matcher.hpp>
#include <blackbase/xorstr.hpp>


#define NET_LIBRARY_PATTERN xorstr_("48 83 EC ? 48 8B 0D ? ? ? ? 48 8B 01 FF 50 38 B0 01 48 83 C4 ? C3")
#define NET_LIBRARY_MODULE xorstr_("gta-net-five.dll")
#define NET_LIBRARY_OFFSET 0x4

namespace aio
{
    static std::string sanitizeUrl(const std::string& url)
    {
        std::string sanitized;
        sanitized.reserve(url.size());

        for (char c : url)
        {
            if (std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_')
            {
                sanitized += c;
            }
            else
            {
                sanitized += '_';
            }
        }

        return sanitized;
    }
    
    static fx::NetLibrary* GetNetLibrary()
    {
        static fx::NetLibrary** netLibrary = []() -> fx::NetLibrary**
        {
            blackbase::Pattern p(NET_LIBRARY_PATTERN);
            blackbase::Matcher m(NET_LIBRARY_MODULE);

            auto match = m.FindFirst(p);
            if (!match.has_value())
            {
                return nullptr;
            }

            return match->Move(NET_LIBRARY_OFFSET).ResolveRelative().As<fx::NetLibrary**>();
        }();

        if (netLibrary)
        {
            return *netLibrary;
        }

        return nullptr;
    }

    NetLibraryManager& NetLibraryManager::GetInstance()
    {
        static NetLibraryManager instance;
        return instance;
    }

    std::string NetLibraryManager::GetCurrentServerUrl() const
    {
        auto netLibrary = GetNetLibrary();
        if (netLibrary)
        {
            return netLibrary->m_currentServerUrl;
        }

        return {};
    }

    std::string NetLibraryManager::GetCurrentServerUrlPathSafe() const
    {
        return sanitizeUrl(GetCurrentServerUrl());
    }
}