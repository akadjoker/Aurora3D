#ifndef __Aurora_FileSystem_H__
#define __Aurora_FileSystem_H__

#include "Aurora/ByteArray.h"
#include <string>
#include <vector>

namespace Aurora
{

class ZipArchive;

/**
 * Abstract base class for cross-platform file system operations.
 * Platform-specific implementations (e.g., SDL) must inherit from this.
 *
 * exists()/resolve()/readBinary()/readText() are implemented once here: they
 * first search mounted zip archives (see mountArchive), then fall back to the
 * concrete subclass's disk access (existsOnDisk/resolveOnDisk/readBinaryOnDisk).
 */
class FileSystem
{
public:
    virtual ~FileSystem();

    // Registers a folder to search for assets, tried in the order added.
    virtual void addSearchPath(const std::string& path) = 0;
    virtual const std::vector<std::string>& getSearchPaths() const = 0;

    // Mounts a .zip archive (resolved through the concrete filesystem's search
    // paths/disk access, same as any other asset) so its entries are found by
    // exists()/readBinary()/readText() alongside plain files. Archives are
    // searched in mount order, before falling back to on-disk lookups.
    bool mountArchive(const std::string& zipPath);

    bool exists(const std::string& name) const;

    // Returns the first resolved full path for "name" across search paths,
    // or an empty string if not found. Only meaningful for on-disk files;
    // entries inside mounted archives have no real path and resolve empty.
    std::string resolve(const std::string& name) const;

    ByteArray readBinary(const std::string& name) const;
    std::string readText(const std::string& name) const;

    // Writes straight to `path` (no search-path resolution - unlike
    // reading, there's no existing file to find candidates for, so the
    // caller gives a real path, e.g. one of its own getSearchPaths()
    // entries + a filename). Archives are read-only and never involved.
    // Returns false on any I/O failure (logged by the platform backend).
    bool writeBinary(const std::string& path, const ByteArray& data) const;
    bool writeText(const std::string& path, const std::string& text) const;

    // Real on-disk directory browsing (file/folder-open dialogs, etc.) —
    // unlike exists()/readBinary()/... above, this is NOT archive-aware and
    // NOT search-path-relative: it lists exactly what's on disk at `path`,
    // same distinction Irrlicht draws between IFileSystem (path resolution)
    // and IFileList (a literal directory's contents). Implemented once here
    // (not per-platform) via POSIX dirent/stat or Win32 FindFirstFile.
    struct DirEntry
    {
        std::string name; // filename/dirname only, no path
        bool isDirectory;
        uint64 size;       // bytes; 0 for directories
        int64 modifiedTime; // seconds since epoch, for Detail-view sorting/display
    };
    std::vector<DirEntry> listDirectory(const std::string& path) const;
    bool isDirectory(const std::string& path) const;
    std::string getWorkingDirectory() const;
    bool setWorkingDirectory(const std::string& path);

    /**
     * Get the singleton instance of the file system.
     * The platform must initialize this with a concrete implementation.
     */
    static FileSystem& getSingleton();

    /**
     * Set the concrete implementation for the singleton.
     * Call this during platform initialization.
     * NOTE: The FileSystem takes ownership and will delete the instance.
     */
    static void setImplementation(FileSystem* impl);

protected:
    // Defined out-of-line (in FileSystem.cpp, where ZipArchive is a complete
    // type) since mArchives is a vector<ZipArchive*>.
    FileSystem();

    // Concrete platform disk access, implemented by subclasses (e.g. SDL).
    virtual bool existsOnDisk(const std::string& name) const = 0;
    virtual std::string resolveOnDisk(const std::string& name) const = 0;
    virtual ByteArray readBinaryOnDisk(const std::string& name) const = 0;
    virtual bool writeBinaryOnDisk(const std::string& path, const ByteArray& data) const = 0;

    std::vector<std::string> mSearchPaths;

private:
    // Owned by this FileSystem; deleted in the destructor.
    std::vector<ZipArchive*> mArchives;
};

} // namespace Aurora

#endif
