/** ****************************************************************************
  Aurora FileSystem base implementation (static methods only).
  Platform-specific implementations inherit from FileSystem and provide
  the actual I/O operations.
**************************************************************************** */
#include "Aurora/FileSystem.h"

namespace Aurora
{

static FileSystem* gFileSystemInstance = 0;

FileSystem& FileSystem::getSingleton()
{
    if (!gFileSystemInstance)
    {
        // This should never happen if the platform initialized properly
        // For now, return a dummy instance to avoid crashes
        static bool warned = false;
        if (!warned)
        {
            // Log::error("FileSystem::setImplementation() must be called before getSingleton()");
            warned = true;
        }
        // Return a minimal default implementation if none set
        static FileSystem* dummy = 0;
        if (!dummy)
        {
            // Create a minimal stub implementation as fallback
            class DummyFileSystem : public FileSystem
            {
            public:
                void addSearchPath(const std::string& path) override { mSearchPaths.push_back(path); }
                const std::vector<std::string>& getSearchPaths() const override { return mSearchPaths; }
                bool exists(const std::string&) const override { return false; }
                std::string resolve(const std::string&) const override { return ""; }
                ByteArray readBinary(const std::string&) const override { return ByteArray(); }
                std::string readText(const std::string&) const override { return ""; }
            };
            static DummyFileSystem dummyInstance;
            dummy = &dummyInstance;
        }
        return *dummy;
    }
    return *gFileSystemInstance;
}

void FileSystem::setImplementation(FileSystem* impl)
{
    // Delete the old implementation if exists
    if (gFileSystemInstance)
    {
        delete gFileSystemInstance;
    }
    gFileSystemInstance = impl;
}

} // namespace Aurora
