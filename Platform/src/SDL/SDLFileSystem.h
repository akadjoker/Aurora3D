/** ****************************************************************************
  SDL-based FileSystem implementation.
  Uses SDL file I/O functions for cross-platform support.
**************************************************************************** */
#ifndef __Aurora_SDLFileSystem_H__
#define __Aurora_SDLFileSystem_H__

#include "Aurora/FileSystem.h"

struct SDL_RWops;

namespace Aurora
{

/**
 * SDL implementation of FileSystem using SDL_RWops for cross-platform I/O.
 */
class SDLFileSystem : public FileSystem
{
public:
    SDLFileSystem();
    virtual ~SDLFileSystem();

    void addSearchPath(const std::string& path) override;
    const std::vector<std::string>& getSearchPaths() const override;

protected:
    bool existsOnDisk(const std::string& name) const override;
    std::string resolveOnDisk(const std::string& name) const override;
    ByteArray readBinaryOnDisk(const std::string& name) const override;
    bool writeBinaryOnDisk(const std::string& path, const ByteArray& data) const override;

private:
    bool fileReadable(const std::string& path) const;
    SDL_RWops* openFile(const std::string& path) const;
};

} // namespace Aurora

#endif