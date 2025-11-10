#include <thread>
#include <Windows.h>
#include <fstream>
#include <filesystem>

#include <aio/main.hpp>
#include <aio/rage.hpp>
#include <aio/component.hpp>

namespace aio
{
    void main(void* arg)
    {
        static auto& fileManager = aio::rage::FileManager::GetInstance();
        static auto& componentManager = aio::ComponentManager::GetInstance();

        std::ofstream log("aio_log.txt");
        log << "Logging started..." << std::endl;
        componentManager.InitializeComponents(log);

        while (!GetAsyncKeyState(VK_END))
        {
            componentManager.TickComponents();
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }

        componentManager.ShutdownComponents();
        log.close();
        FreeLibraryAndExitThread(static_cast<HMODULE>(arg), 0);
    }
}