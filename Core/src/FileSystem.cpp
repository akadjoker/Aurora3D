  
#include "Aurora/FileSystem.h"
#include "Aurora/ZipArchive.h"
#include "Aurora/Log.h"

namespace Aurora
{

FileSystem::FileSystem() {}

FileSystem::~FileSystem()
{
    for (ZipArchive* archive : mArchives)
        delete archive;
    mArchives.clear();
}

bool FileSystem::mountArchive(const std::string& zipPath)
{
    ByteArray data = readBinaryOnDisk(zipPath);
    if (data.empty())
    {
        Log::error("FileSystem: could not read archive %s", zipPath.c_str());
        return false;
    }

    ZipArchive* archive = new ZipArchive();
    if (!archive->openFromMemory(std::move(data)))
    {
        Log::error("FileSystem: failed to open archive %s", zipPath.c_str());
        delete archive;
        return false;
    }

    mArchives.push_back(archive);
    return true;
}

bool FileSystem::exists(const std::string& name) const
{
    for (const ZipArchive* archive : mArchives)
    {
        if (archive->exists(name))
            return true;
    }
    return existsOnDisk(name);
}

std::string FileSystem::resolve(const std::string& name) const
{
    return resolveOnDisk(name);
}

ByteArray FileSystem::readBinary(const std::string& name) const
{
    for (const ZipArchive* archive : mArchives)
    {
        if (archive->exists(name))
            return archive->readBinary(name);
    }
    return readBinaryOnDisk(name);
}

std::string FileSystem::readText(const std::string& name) const
{
    ByteArray data = readBinary(name);
    if (data.empty())
        return std::string();
    return std::string(reinterpret_cast<const char*>(data.data()), data.size());
}

bool FileSystem::writeBinary(const std::string& path, const ByteArray& data) const
{
    return writeBinaryOnDisk(path, data);
}

bool FileSystem::writeText(const std::string& path, const std::string& text) const
{
    // Non-owning view over the string's own bytes - writeBinaryOnDisk only
    // reads from it, never frees or reallocates it.
    ByteArray view(const_cast<uint8*>(reinterpret_cast<const uint8*>(text.data())), text.size(), false);
    return writeBinaryOnDisk(path, view);
}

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
            protected:
                bool existsOnDisk(const std::string&) const override { return false; }
                std::string resolveOnDisk(const std::string&) const override { return ""; }
                ByteArray readBinaryOnDisk(const std::string&) const override { return ByteArray(); }
                bool writeBinaryOnDisk(const std::string&, const ByteArray&) const override { return false; }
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
