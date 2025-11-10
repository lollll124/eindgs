#include <Windows.h>
#include <format>
#include <thread>
#include <filesystem>
#include <fstream>
#include <vector>

#include <aio/component.hpp>
#include <aio/resource_manager.hpp>
#include <aio/rage.hpp>
#include <aio/net_library.hpp>

#include <blackbase/library/library.hpp>
#include <blackbase/xorstr.hpp>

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

    static std::string GetCachePath()
    {
        static auto adhesive = blackbase::Library::FindByName(xorstr_("adhesive.dll"));
        if (adhesive.has_value())
        {
            return "compcache:/";
        }
        else
        {
            return "cache:/";
        }
    }

    class StreamingDumper : public Component
    {
    private:
        std::ofstream* m_Log;

    public:
        virtual ~StreamingDumper() = default;

        void Initialize(std::ofstream& log) override
        {
            m_Log = &log;
            log << "[StreamingDumper] Initialized." << std::endl;
        }

        void Shutdown() override
        {
            // No specific shutdown actions needed
        }

        void OnTick() override
        {
            static auto& resourceManager = aio::ResourceManager::GetInstance();
            static auto& fileManager     = aio::rage::FileManager::GetInstance();
            static auto& netLibrary      = aio::NetLibraryManager::GetInstance();

            static auto appDataPath = GetAppDataPath();

            if (GetAsyncKeyState(VK_F6) & 0x8000)
            {
                auto serverUrl = netLibrary.GetCurrentServerUrlPathSafe();

                for (const auto& resource : resourceManager.GetResources())
                {
                    for (const auto& [filePath, fileSize] : resourceManager.GetStreamingFilesForResource(resource))
                    {
                        std::string realPath = std::format("{}{}/{}", GetCachePath(), resource->m_name, filePath);
                        std::string savePath = std::format("{}{}/streaming_files/{}/{}", appDataPath, serverUrl, resource->m_name, filePath);

                        auto file = fileManager.GetFile(realPath);
                        if (!file)
                        {
                            *m_Log << "[StreamingDumper] File not found: " << realPath << std::endl;
                            continue;
                        }

                        size_t mutFileSize = fileSize;
                        auto content = file->GetContent(&mutFileSize);
                        if (!content || content->empty())
                        {
                            *m_Log << "[StreamingDumper] Failed to read content for file: " << realPath << std::endl;
                            continue;
                        }

                        std::filesystem::path saveDir = std::filesystem::path(savePath).parent_path();
                        std::filesystem::create_directories(saveDir);
                        std::ofstream outFile(savePath, std::ios::binary);
                        if (outFile.is_open())
                        {
                            outFile.write(reinterpret_cast<const char*>(content->data()), mutFileSize);
                            outFile.close();
                        }
                        else
                        {
                            *m_Log << "[StreamingDumper] Failed to open output file: " << savePath << std::endl;
                        }
                    }
                }

                *m_Log << "[StreamingDumper] Dump completed for server: " << serverUrl << std::endl;
                // Prevent multiple dumps on a single key press
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
        }
    };

    static auto registrationIndex = aio::ComponentManager::GetInstance().RegisterComponent(std::make_shared<StreamingDumper>());
}