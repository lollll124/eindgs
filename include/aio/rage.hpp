#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <memory>
#include <unordered_set>
#include <optional>

namespace aio::rage
{
    struct File
    {
    public:
        /**
         * @brief Virtual destructor to ensure proper cleanup of derived classes.
         */
        virtual ~File() = default;

        /**
         * @brief Retrieves the path of the file.
         * @return The file path as a string.
         */
        virtual std::string GetPath() const = 0;

        /**
         * @brief Retrieves the content of the file as a vector of bytes.
         * @param size (Optional) A pointer to store the size of the content. If provided, it will try to read size bytes from the file. If nullptr, it reads the size returned by GetFileLength.
         */
        virtual std::shared_ptr<std::vector<std::uint8_t>> GetContent(std::optional<std::size_t*> size = std::nullopt) const = 0;
    };

    struct FileManager
    {
    public:
        /**
         * @brief Retrieves the singleton instance of the FileManager.
         */
        static FileManager& GetInstance();
        
    public:
        /**
         * @brief Retrieves all files in the specified directory.
         * @param directoryPath The path of the directory to search.
         * @return A vector of shared pointers to File objects found in the directory.
         */
        std::vector<std::shared_ptr<File>> GetFilesInDirectory(const std::string& directoryPath) const;

        /**
         * @brief Retrieves a file by its path.
         * @param filePath The path of the file to retrieve.
         * @return A shared pointer to the File object if found, otherwise nullptr.
         */
        std::shared_ptr<File> GetFile(const std::string& filePath);
    };
}