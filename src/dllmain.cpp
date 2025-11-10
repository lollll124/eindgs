#include <Windows.h>

#include <aio/main.hpp>

DWORD WINAPI ThreadMain(LPVOID lpParam)
{
    aio::main(lpParam);

    return 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH)
    {
        // Create a new thread to run the entry point
        HANDLE thread = CreateThread(NULL, 0, ThreadMain, hModule, 0, NULL);
        if (!thread)
        {
            return FALSE; // Failed to create thread
        }
        
        CloseHandle(thread); // Close the thread handle as we don't need it anymore
    }

    return TRUE; // Successful initialization
}