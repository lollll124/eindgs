#include <aio/resource_manager.hpp>
#include <aio/fx/defs.hpp>

#include <blackbase/pattern/matcher.hpp>
#include <blackbase/xorstr.hpp>

#define CURRENT_RESOURCES_PATTERN xorstr_("48 8D 0D ? ? ? ? E8 ? ? ? ? EB 21 ? ?")
#define CURRENT_RESOURCES_MODULE  xorstr_("citizen-resources-core.dll")

#define RESOURCE_CACHE_ENTRY_LIST_PATTERN xorstr_("FF 10 48 8B 08 48 8B 05 ? ? ? ? 48 8B 51 ? 48 83 3C C2 ?")
#define RESOURCE_CACHE_ENTRY_LIST_MODULE  xorstr_("citizen-resources-client.dll")
#define RESOURCE_CACHE_ENTRY_LIST_OFFSET  0x5

template<typename T>
static fx::fwRefContainer<T> GetComponentForResource(fx::ResourceImpl* resource, const size_t msId)
{
    if (resource == nullptr)
    {
        return nullptr;
    }

    auto registry = resource->m_instanceRegistry.registry;
    if (registry.GetRef() == nullptr)
    {
        return nullptr;
    }

    auto instances = registry->m_instances;
    if (msId >= instances.size())
    {
        return nullptr;
    }

    auto instanceContainer = instances[msId];
    if (instanceContainer.GetRef() == nullptr)
    {
        return nullptr;
    }

    return fx::fwRefContainer<T>(instanceContainer);
}

namespace aio
{
    ResourceManager& ResourceManager::GetInstance()
    {
        static ResourceManager instance;
        return instance;
    }

    std::vector<fx::ResourceImpl*> ResourceManager::GetResources() const
    {
        static std::vector<fx::ResourceImpl*>* resources = []() -> decltype(resources)
        {
            blackbase::Pattern p(CURRENT_RESOURCES_PATTERN);
            blackbase::Matcher m(CURRENT_RESOURCES_MODULE);

            auto match = m.FindFirst(p);
            if (!match.has_value())
            {
                return nullptr;
            }

            return match->ResolveRelative().As<decltype(resources)>();
        }();

        if (resources == nullptr)
        {
            return {};
        }

        return *resources;
    }

    std::set<std::pair<std::string, std::size_t>> ResourceManager::GetStreamingFilesForResource(fx::ResourceImpl* resource) const
    {
        static std::size_t resourceCacheEntryListMsId = []() -> std::size_t
        {
            blackbase::Pattern p(RESOURCE_CACHE_ENTRY_LIST_PATTERN);
            blackbase::Matcher m(RESOURCE_CACHE_ENTRY_LIST_MODULE);

            auto match = m.FindFirst(p);
            if (!match.has_value())
            {
                return -1;
            }

            return *match->Move(RESOURCE_CACHE_ENTRY_LIST_OFFSET).ResolveRelative().As<std::size_t*>();
        }();

        if (resourceCacheEntryListMsId == -1)
        {
            return {};
        }

        auto resourceCacheEntryList = GetComponentForResource<fx::ResourceCacheEntryList>(resource, resourceCacheEntryListMsId);
        if (resourceCacheEntryList.GetRef() == nullptr)
        {
            return {};
        }

        std::set<std::pair<std::string, std::size_t>> result;
        for (const auto& [name, entry] : resourceCacheEntryList->m_entries)
        {
            if (entry.basename.contains("resource.rpf"))
            {
                continue;
            }

            if (entry.extData.contains("rawSize"))
            {
                result.emplace(name, std::stoull(entry.extData.at("rawSize")));
            }
            else
            {
                result.emplace(name, entry.size);
            }
        }

        return result;
    }
}