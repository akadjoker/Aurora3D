/** ****************************************************************************
  SDL FileSystem implementation.
  Uses SDL_RWops for cross-platform file I/O.
  Must be constructed after SDL_Init has been called.
**************************************************************************** */
#include "SDLFileSystem.h"
#include "Aurora/Log.h"
#include <SDL2/SDL.h>

namespace Aurora
{

SDLFileSystem::SDLFileSystem()
{
}

SDLFileSystem::~SDLFileSystem()
{
}

bool SDLFileSystem::fileReadable(const std::string& path) const
{
    SDL_RWops* rw = SDL_RWFromFile(path.c_str(), "rb");
    if (!rw)
        return false;
    
    Sint64 size = SDL_RWsize(rw);
    SDL_RWclose(rw);
    
    return size >= 0;
}

SDL_RWops* SDLFileSystem::openFile(const std::string& path) const
{
    return SDL_RWFromFile(path.c_str(), "rb");
}

void SDLFileSystem::addSearchPath(const std::string& path)
{
    mSearchPaths.push_back(path);
}

const std::vector<std::string>& SDLFileSystem::getSearchPaths() const
{
    return mSearchPaths;
}

std::string SDLFileSystem::resolve(const std::string& name) const
{
    // First check if name is an absolute path or exists in current directory
    if (fileReadable(name))
        return name;

    // Search through registered paths
    for (const std::string& dir : mSearchPaths)
    {
        std::string full = dir.empty() ? name : dir + "/" + name;
        if (fileReadable(full))
            return full;
    }

    return "";
}

bool SDLFileSystem::exists(const std::string& name) const
{
    return !resolve(name).empty();
}

ByteArray SDLFileSystem::readBinary(const std::string& name) const
{
    std::string path = resolve(name);
    if (path.empty())
    {
        Log::error("SDLFileSystem: file not found: %s", name.c_str());
        return ByteArray();
    }

    SDL_RWops* rw = openFile(path);
    if (!rw)
    {
        Log::error("SDLFileSystem: failed to open %s", path.c_str());
        return ByteArray();
    }

    // Get file size
    Sint64 size = SDL_RWsize(rw);
    if (size <= 0)
    {
        SDL_RWclose(rw);
        Log::error("SDLFileSystem: invalid file size for %s", path.c_str());
        return ByteArray();
    }

    // Allocate buffer and read data
    ByteArray data(static_cast<size_t>(size));
    size_t read = SDL_RWread(rw, data.data(), 1, data.size());
    SDL_RWclose(rw);

    if (read != data.size())
    {
        Log::error("SDLFileSystem: short read on %s", path.c_str());
        return ByteArray();
    }

    return data;
}

std::string SDLFileSystem::readText(const std::string& name) const
{
    ByteArray data = readBinary(name);
    if (data.empty())
        return std::string();
    return std::string(reinterpret_cast<const char*>(data.data()), data.size());
}

} // namespace Aurora