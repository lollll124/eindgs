#pragma once
#include <vector>
#include <set>
#include <aio/fx/defs.hpp>

namespace aio
{
    class ResourceManager
    {
    public:
        static ResourceManager& GetInstance();

    public:
        std::vector<fx::ResourceImpl*> GetResources() const;

    public:
        /**
         * @brief Gets a list of streaming files for a resource.
         * @param resource The resource to get streaming files for.
         * @return A set of pairs containing the file path and its size. 
         */
        std::set<std::pair<std::string, std::size_t>> GetStreamingFilesForResource(fx::ResourceImpl* resource) const;
    };
}