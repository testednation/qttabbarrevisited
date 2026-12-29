// QTTabBar Native Text Encoding Detector & Preview Loader
// Replaces managed QTTabBar/TxtEnc.cs & Multilang COM interop with pure C++.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace qt {

enum class TextEncoding {
    Unknown,
    ASCII,
    UTF8,
    UTF8_BOM,
    UTF16_LE,
    UTF16_BE,
    UTF32_LE,
    UTF32_BE,
    ShiftJIS,
    GBK,
    Windows1252,
    Binary,
};

struct TextPreviewResult {
    TextEncoding encoding   = TextEncoding::Unknown;
    std::wstring text;
    size_t       bytes_read = 0;
    bool         truncated  = false;
};

const wchar_t* EncodingName(TextEncoding enc);

// Detect encoding from raw byte buffer (checks BOMs, binary NULs, valid UTF-8, CJK heuristics).
TextEncoding DetectTextEncoding(const uint8_t* data, size_t len);

// Decode raw byte buffer into std::wstring (UTF-16 on Windows, UTF-32 on Linux).
std::wstring DecodeToWide(const uint8_t* data, size_t len, TextEncoding enc);

// Load up to max_bytes / max_lines from a file for fast hover preview tooltips.
bool LoadTextPreviewFile(const std::wstring& file_path,
                         size_t max_bytes,
                         size_t max_lines,
                         TextPreviewResult& out);

} // namespace qt
