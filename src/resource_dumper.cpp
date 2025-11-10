#include <Windows.h>
#include <format>
#include <thread>
#include <filesystem>
#include <fstream>

#include <aio/component.hpp>
#include <aio/resource_manager.hpp>
#include <aio/rage.hpp>
#include <aio/net_library.hpp>

namespace aio::components
{
    static std::string GetAppDataPath()
    {
        auto appData = std::getenv("APPDATA");
        if (appData)
        {
            return std::string(appData) + "\\AIO\\";
        }

        return {};
    }

    class ResourceDumper : public Component
    {
    private:
        std::ofstream* m_Log;

    public:
        virtual ~ResourceDumper() = default;

        void Initialize(std::ofstream& log) override
        {
            m_Log = &log;
            (*m_Log) << "[ResourceDumper] Initialized." << std::endl;
        }

        void Shutdown() override
        {
            (*m_Log) << "[ResourceDumper] Shutdown." << std::endl;
        }

        void OnTick() override
        {
            static auto& resourceManager = aio::ResourceManager::GetInstance();
            static auto& fileManager     = aio::rage::FileManager::GetInstance();
            static auto& netLibrary      = aio::NetLibraryManager::GetInstance();

            static auto appDataPath = GetAppDataPath();
            static std::vector<std::thread> dumpThreads;
        
            if (GetAsyncKeyState(VK_F5) & 0x8000)
            {
                auto serverUrl = netLibrary.GetCurrentServerUrlPathSafe();

                for (const auto& resource : resourceManager.GetResources())
                {
                    dumpThreads.emplace_back([m_Log = this->m_Log, serverUrl, resource]
                    {
                        auto resourcePath = std::format("resources:/{}/", resource->m_name);

                        for (const auto& file : fileManager.GetFilesInDirectory(resourcePath))
                        {
                            static std::string prefix = "resources:/";
                            auto withoutPrefix = file->GetPath().substr(prefix.size());

                            auto outPath = std::format("{}{}/resources/{}", appDataPath, serverUrl, withoutPrefix);
                            auto outAbsolutePath = std::filesystem::path(outPath);
                            std::filesystem::create_directories(outAbsolutePath.parent_path());

                            auto content = file->GetContent();
                            if (!content)
                            {
                                (*m_Log) << std::format("[ResourceDumper]   Failed to get content for file: {}", outPath) << std::endl;
                                continue;
                            }

                            std::ofstream outFile(outPath, std::ios::binary);
                            if (outFile.is_open())
                            {
                                outFile.write(reinterpret_cast<const char*>(content->data()), content->size());
                                outFile.close();
                            }
                            else
                            {
                                (*m_Log) << std::format("[ResourceDumper]   Failed to open output file: {}", outPath) << std::endl;
                            }
                        }
                    });
                }

                for (auto& thread : dumpThreads)
                {
                    if (thread.joinable())
                    {
                        thread.join();
                    }
                }
                dumpThreads.clear();

                (*m_Log) << std::format("[ResourceDumper] Dump completed for server: {}", serverUrl) << std::endl;
                std::this_thread::sleep_for(std::chrono::milliseconds(500));
            }
        }
    };

    static auto registrationIndex = ComponentManager::GetInstance().RegisterComponent(std::make_shared<ResourceDumper>());
}