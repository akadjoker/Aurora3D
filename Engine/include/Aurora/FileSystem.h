/** ****************************************************************************
  Aurora Engine - cross-platform file system with resource search paths.
  Abstract interface that must be implemented by platform-specific code.
  The engine knows nothing about the underlying I/O implementation.
**************************************************************************** */
#ifndef __Aurora_FileSystem_H__
#define __Aurora_FileSystem_H__

#include "Aurora/ByteArray.h"
#include <string>
#include <vector>

namespace Aurora
{

/**
 * Abstract base class for cross-platform file system operations.
 * Platform-specific implementations (e.g., SDL) must inherit from this.
 */
class FileSystem
{
public:
    virtual ~FileSystem() {}

    // Registers a folder to search for assets, tried in the order added.
    virtual void addSearchPath(const std::string& path) = 0;
    virtual const std::vector<std::string>& getSearchPaths() const = 0;

    virtual bool exists(const std::string& name) const = 0;

    // Returns the first resolved full path for "name" across search paths,
    // or an empty string if not found.
    virtual std::string resolve(const std::string& name) const = 0;

    virtual ByteArray readBinary(const std::string& name) const = 0;
    virtual std::string readText(const std::string& name) const = 0;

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
    FileSystem() {}
    std::vector<std::string> mSearchPaths;
};

} // namespace Aurora

#endif
