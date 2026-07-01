#pragma once
#include <cstring>

namespace ota {

inline bool hasBinExtension(const char *filename) {
    size_t len = strlen(filename);
    if (len < 4) return false;
    const char *ext = filename + len - 4;
    return strcmp(ext, ".bin") == 0;
}

// maxSize is the running app's own OTA slot capacity (the free slot the
// upload will be written into is the same size as this one).
inline bool isUploadSizeValid(size_t contentLength, size_t maxSize) {
    return contentLength > 0 && contentLength <= maxSize;
}

} // namespace ota
