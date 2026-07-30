/** ****************************************************************************
  Minimal read-only ZIP archive reader, backed by miniz (single-file,
  header+source, MIT licensed, vendored in extern/miniz). Used by
  FileSystem::mountArchive() to let asset packs be searched alongside plain
  directories.
**************************************************************************** */
#ifndef __Aurora_ZipArchive_H__
#define __Aurora_ZipArchive_H__

#include "Aurora/ByteArray.h"
#include "miniz.h"
#include <string>

namespace Aurora
{

class ZipArchive
{
public:
    ZipArchive();
    ~ZipArchive();

    ZipArchive(const ZipArchive&) = delete;
    ZipArchive& operator=(const ZipArchive&) = delete;

    // Parses the central directory of a zip file already loaded into memory.
    // Takes ownership of the raw zip bytes (kept around for on-demand reads).
    bool openFromMemory(ByteArray&& zipData);

    bool exists(const std::string& name) const;
    ByteArray readBinary(const std::string& name) const;

private:
    static std::string normalize(const std::string& name);

    ByteArray mData;
    mz_zip_archive mZip;
    bool mOpen;
};

} // namespace Aurora

#endif
