// QTTabBar Native Cryptographic File Hasher (MD5, SHA-1, SHA-256, SHA-512)
// Pure zero-dependency C++ implementation with streaming progress & cancellation.

#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include "qt_enums.h"

namespace qt {

// Returns false from callback to cancel hashing.
using HashProgressCallback = std::function<bool(uint64_t bytes_done, uint64_t total_bytes)>;

struct FileHashResult {
    bool         ok        = false;
    bool         cancelled = false;
    std::string  hex_lower;
    std::wstring hex_upper;
    uint64_t     file_size = 0;
};

// Compute hash of an in-memory buffer (returns lowercase hex string).
std::string ComputeBufferHash(HashAlgorithm algo, const uint8_t* data, size_t len);
std::string ComputeStringHash(HashAlgorithm algo, const std::string& text);

// Compute hash of a file on disk with streaming 64 KB chunks and optional progress callback.
FileHashResult ComputeFileHash(HashAlgorithm algo,
                               const std::wstring& file_path,
                               HashProgressCallback progress_cb = nullptr);

const wchar_t* HashAlgorithmName(HashAlgorithm algo);

} // namespace qt
