
#include "Aurora/FileSystem.h"
#include "Aurora/ZipArchive.h"
#include "Aurora/Log.h"

#if defined(_WIN32)
    #include <windows.h>
    #include <direct.h>
    #define getcwd _getcwd
    #define chdir _chdir
#else
    #include <dirent.h>
    #include <sys/stat.h>
    #include <unistd.h>
#endif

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

std::vector<FileSystem::DirEntry> FileSystem::listDirectory(const std::string& path) const
{
    std::vector<DirEntry> entries;

#if defined(_WIN32)
    std::string pattern = path.empty() ? "*" : path + "\\*";
    WIN32_FIND_DATAA findData;
    HANDLE h = FindFirstFileA(pattern.c_str(), &findData);
    if (h == INVALID_HANDLE_VALUE)
        return entries;

    do
    {
        std::string name = findData.cFileName;
        if (name == "." || name == "..")
            continue;
        DirEntry entry;
        entry.name = name;
        entry.isDirectory = (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        entry.size = (static_cast<uint64>(findData.nFileSizeHigh) << 32) | findData.nFileSizeLow;
        int64 fileTime = (static_cast<int64>(findData.ftLastWriteTime.dwHighDateTime) << 32) |
                         findData.ftLastWriteTime.dwLowDateTime;
        entry.modifiedTime = fileTime / 10000000LL - 11644473600LL;
        entries.push_back(entry);
    } while (FindNextFileA(h, &findData));
    FindClose(h);
#else
    DIR* dir = opendir(path.empty() ? "." : path.c_str());
    if (!dir)
        return entries;

    struct dirent* de;
    while ((de = readdir(dir)) != nullptr)
    {
        std::string name = de->d_name;
        if (name == "." || name == "..")
            continue;

        std::string full = path.empty() ? name : path + "/" + name;
        struct stat st;
        bool haveStat = stat(full.c_str(), &st) == 0;
        DirEntry entry;
        entry.name = name;
        entry.isDirectory = haveStat && S_ISDIR(st.st_mode);
        entry.size = haveStat ? static_cast<uint64>(st.st_size) : 0;
        entry.modifiedTime = haveStat ? static_cast<int64>(st.st_mtime) : 0;
        entries.push_back(entry);
    }
    closedir(dir);
#endif

    return entries;
}

bool FileSystem::isDirectory(const std::string& path) const
{
#if defined(_WIN32)
    DWORD attrs = GetFileAttributesA(path.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY);
#else
    struct stat st;
    return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
#endif
}

std::string FileSystem::getWorkingDirectory() const
{
    char buf[1024];
    if (!getcwd(buf, sizeof(buf)))
        return "";
    return std::string(buf);
}

bool FileSystem::setWorkingDirectory(const std::string& path)
{
    return chdir(path.c_str()) == 0;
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
