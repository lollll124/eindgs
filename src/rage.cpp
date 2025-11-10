#include <fstream>

#include <aio/rage.hpp>

#include <blackbase/pattern/matcher.hpp>
#include <blackbase/library/library.hpp>
#include <blackbase/xorstr.hpp>
#include <format>

#define GET_DEVICE_PATTERN xorstr_("41 B8 07 00 00 00 48 8B F1 E8")

template<typename R, typename... Args>
R CallVirtualFunction(void* object, size_t index, Args... args)
{
    using VTable = R(*)(void*, Args...);

    auto vtable = *reinterpret_cast<VTable**>(object);
    return vtable[index](object, args...);
}

namespace aio::rage
{
    struct fiDevice;
    using GetDeviceFunction = fiDevice*(*)(const char *name, bool allowRoot);
    using THandle = std::uint64_t;
    constexpr static auto InvalidHandleValue = THandle(-1);

    static GetDeviceFunction s_GetDeviceFunction = []() -> GetDeviceFunction
    {
        blackbase::Pattern p(GET_DEVICE_PATTERN);
        auto currentModule = blackbase::Library::GetCurrent();
        if (!currentModule)
        {
            return nullptr;
        }

        blackbase::Matcher m(currentModule->GetBaseAddress(), currentModule->GetEndAddress());
        auto match = m.FindFirst(p);

        if (!match.has_value())
        {
            return nullptr;
        }

        return match->Move(-0x1F).As<GetDeviceFunction>();
    }();

    struct alignas(8) fiFindData
    {
        char fileName[256];

        std::uint64_t fileSize;
        struct _FILETIME
        {
            std::uint32_t dwLowDateTime;
            std::uint32_t dwHighDateTime;
        } lastWriteTime;

        std::int32_t fileAttributes;
    };

    enum class fiDeviceVtableEntries : std::size_t
    {
        OPEN            = 0x01,
        READ            = 0x06,
        CLOSE           = 0x0C,
        GET_FILE_LENGTH = 0x0F,
        FIND_FIRST      = 0x19,
        FIND_NEXT       = 0x1A,
        FIND_CLOSE      = 0x1B,
        GET_NAME        = 0x2E
    };

    struct FileImpl : public aio::rage::File
    {
    private:
        std::string m_Path;
        
    public:
        std::string GetPath() const override
        {
            return m_Path;
        }

        std::shared_ptr<std::vector<std::uint8_t>> GetContent(std::optional<std::size_t*> size) const override
        {
            if (s_GetDeviceFunction == nullptr)
            {
                return nullptr;
            }

            fiDevice* device = s_GetDeviceFunction(m_Path.c_str(), true);
            if (device == nullptr)
            {
                return nullptr;
            }

            // fiDevice::Open(const char* path, bool readOnly)
            THandle fileHandle = CallVirtualFunction<THandle>(device, static_cast<std::size_t>(fiDeviceVtableEntries::OPEN), m_Path.c_str(), true);
            if (fileHandle == 0 || fileHandle == InvalidHandleValue)
            {
                // retry
                fileHandle = CallVirtualFunction<THandle>(device, static_cast<std::size_t>(fiDeviceVtableEntries::OPEN), m_Path.c_str(), true);
                if (fileHandle == 0 || fileHandle == InvalidHandleValue)
                {
                    return nullptr;
                }
            }

            std::size_t bytesToRead = 0;
            if (size.has_value() && size.value() != nullptr)
            {
                bytesToRead = *size.value();
            }
            else
            {
                // fiDevice::GetFileLength(THandle handle)
                bytesToRead = CallVirtualFunction<std::size_t>(device, static_cast<std::size_t>(fiDeviceVtableEntries::GET_FILE_LENGTH), fileHandle);
            }

            auto buffer = std::make_shared<std::vector<std::uint8_t>>(bytesToRead);
            if (buffer == nullptr || buffer->empty())
            {
                // fiDevice::Close(THandle handle)
                CallVirtualFunction<void>(device, static_cast<std::size_t>(fiDeviceVtableEntries::CLOSE), fileHandle);
                return nullptr;
            }

            // fiDevice::Read(THandle handle, void* buffer, std::uint32_t size)
            std::size_t bytesRead = CallVirtualFunction<std::size_t>(device, static_cast<std::size_t>(fiDeviceVtableEntries::READ), fileHandle, buffer->data(), bytesToRead);

            if (bytesRead == 0)
            {
                // fiDevice::Close(THandle handle)
                CallVirtualFunction<void>(device, static_cast<std::size_t>(fiDeviceVtableEntries::CLOSE), fileHandle);
                return nullptr;
            }

            // fiDevice::Close(THandle handle)
            CallVirtualFunction<void>(device, static_cast<std::size_t>(fiDeviceVtableEntries::CLOSE), fileHandle);
            return buffer;
        }
    
    public:
        FileImpl(const std::string& path)
            : m_Path(path)
        {
        }
    };

    FileManager& FileManager::GetInstance()
    {
        static FileManager instance;
        return instance;
    }

    std::shared_ptr<File> FileManager::GetFile(const std::string& filePath)
    {
        return std::make_shared<FileImpl>(filePath);
    }

    std::vector<std::shared_ptr<File>> FileManager::GetFilesInDirectory(const std::string& directoryPath) const
    {
        if (s_GetDeviceFunction == nullptr)
        {
            return {};
        }

        fiDevice* device = s_GetDeviceFunction(directoryPath.c_str(), true);
        if (device == nullptr)
        {
            return {};
        }

        fiFindData findData;
        // fiDevice::FindFirst(const char* path, fiFindData* findData)
        THandle findHandle = CallVirtualFunction<THandle>(device, static_cast<std::size_t>(fiDeviceVtableEntries::FIND_FIRST), directoryPath.c_str(), &findData);
        if (findHandle == 0 || findHandle == InvalidHandleValue)
        {
            // retry
            findHandle = CallVirtualFunction<THandle>(device, static_cast<std::size_t>(fiDeviceVtableEntries::FIND_FIRST), directoryPath.c_str(), &findData);
            if (findHandle == 0 || findHandle == InvalidHandleValue)
            {
                return {};
            }
        }

        std::vector<std::shared_ptr<File>> files;
        do
        {
            bool needsTrailingSlash = !directoryPath.empty() && directoryPath.back() != '/' && directoryPath.back() != '\\';
            std::string fullPath = std::format("{}{}{}", directoryPath, needsTrailingSlash ? "/" : "", findData.fileName);

            std::string fileNameString = std::string(findData.fileName);
            bool isDirectory = (findData.fileAttributes & 0x10) != 0;
            bool isDotEntry = (fileNameString == "." || fileNameString == "..") && fileNameString != ".fxap";
            if (isDotEntry)
            {
                continue;
            }

            if (isDirectory)
            {
                auto subdirectoryFiles = GetFilesInDirectory(fullPath + "/");
                files.insert(files.end(), subdirectoryFiles.begin(), subdirectoryFiles.end());
            }
            else
            {
                files.push_back(std::make_shared<FileImpl>(fullPath));
            }
        } // fiDevice::FindNext(THandle handle, fiFindData* findData)
        while (CallVirtualFunction<bool>(device, static_cast<std::size_t>(fiDeviceVtableEntries::FIND_NEXT), findHandle, &findData));
    
        // fiDevice::FindClose(THandle handle)
        CallVirtualFunction<void>(device, static_cast<std::size_t>(fiDeviceVtableEntries::FIND_CLOSE), findHandle);

        return files;
    }
}