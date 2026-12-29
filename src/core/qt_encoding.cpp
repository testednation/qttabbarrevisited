// QTTabBar Native Text Encoding Detector & Preview Loader Implementation

#include "qt/qt_encoding.h"
#include "qt/qt_log.h"
#include <cstdio>
#include <vector>

namespace qt {

const wchar_t* EncodingName(TextEncoding enc) {
    switch (enc) {
        case TextEncoding::ASCII:       return L"ASCII";
        case TextEncoding::UTF8:        return L"UTF-8";
        case TextEncoding::UTF8_BOM:    return L"UTF-8 (BOM)";
        case TextEncoding::UTF16_LE:    return L"UTF-16 LE";
        case TextEncoding::UTF16_BE:    return L"UTF-16 BE";
        case TextEncoding::UTF32_LE:    return L"UTF-32 LE";
        case TextEncoding::UTF32_BE:    return L"UTF-32 BE";
        case TextEncoding::ShiftJIS:    return L"Shift-JIS";
        case TextEncoding::GBK:         return L"GBK";
        case TextEncoding::Windows1252: return L"Windows-1252";
        case TextEncoding::Binary:      return L"Binary";
        default:                        return L"Unknown";
    }
}

static bool IsValidUtf8(const uint8_t* data, size_t len, bool& has_non_ascii) {
    has_non_ascii = false;
    size_t i = 0;
    while (i < len) {
        uint8_t c = data[i];
        if (c < 0x80) {
            ++i;
            continue;
        }
        has_non_ascii = true;
        size_t need = 0;
        uint32_t min_cp = 0;
        uint32_t cp = 0;
        if ((c & 0xE0) == 0xC0)      { need = 1; min_cp = 0x80;    cp = c & 0x1F; }
        else if ((c & 0xF0) == 0xE0) { need = 2; min_cp = 0x800;   cp = c & 0x0F; }
        else if ((c & 0xF8) == 0xF0) { need = 3; min_cp = 0x10000; cp = c & 0x07; }
        else return false;

        if (i + need >= len) {
            // Allow truncation at exact read buffer boundary
            return true;
        }
        for (size_t k = 1; k <= need; ++k) {
            uint8_t cc = data[i + k];
            if ((cc & 0xC0) != 0x80) return false;
            cp = (cp << 6) | (cc & 0x3F);
        }
        if (cp < min_cp || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
            return false;
        }
        i += need + 1;
    }
    return true;
}

TextEncoding DetectTextEncoding(const uint8_t* data, size_t len) {
    if (!data || len == 0) return TextEncoding::ASCII;

    // BOM detection
    if (len >= 4) {
        if (data[0] == 0xFF && data[1] == 0xFE && data[2] == 0x00 && data[3] == 0x00)
            return TextEncoding::UTF32_LE;
        if (data[0] == 0x00 && data[1] == 0x00 && data[2] == 0xFE && data[3] == 0xFF)
            return TextEncoding::UTF32_BE;
    }
    if (len >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF) {
        return TextEncoding::UTF8_BOM;
    }
    if (len >= 2) {
        if (data[0] == 0xFF && data[1] == 0xFE) return TextEncoding::UTF16_LE;
        if (data[0] == 0xFE && data[1] == 0xFF) return TextEncoding::UTF16_BE;
    }

    // Heuristic UTF-16 without BOM (lots of alternating NUL bytes)
    size_t even_nuls = 0, odd_nuls = 0, ctrl_bytes = 0;
    for (size_t i = 0; i < len; ++i) {
        if (data[i] == 0) {
            if ((i & 1) == 0) ++even_nuls;
            else ++odd_nuls;
        } else if (data[i] < 0x09 || (data[i] > 0x0D && data[i] < 0x20 && data[i] != 0x1B)) {
            ++ctrl_bytes;
        }
    }
    if (len >= 4 && odd_nuls > len / 4 && even_nuls == 0) return TextEncoding::UTF16_LE;
    if (len >= 4 && even_nuls > len / 4 && odd_nuls == 0) return TextEncoding::UTF16_BE;
    if (even_nuls + odd_nuls > 0 || ctrl_bytes * 10 > len) return TextEncoding::Binary;

    bool has_non_ascii = false;
    if (IsValidUtf8(data, len, has_non_ascii)) {
        return has_non_ascii ? TextEncoding::UTF8 : TextEncoding::ASCII;
    }

    // Check Shift-JIS vs GBK double-byte heuristics
    size_t sjis_pairs = 0, gbk_pairs = 0;
    for (size_t i = 0; i + 1 < len; ++i) {
        uint8_t b1 = data[i], b2 = data[i + 1];
        if (((b1 >= 0x81 && b1 <= 0x9F) || (b1 >= 0xE0 && b1 <= 0xFC)) &&
            ((b2 >= 0x40 && b2 <= 0x7E) || (b2 >= 0x80 && b2 <= 0xFC))) {
            ++sjis_pairs;
        }
        if ((b1 >= 0x81 && b1 <= 0xFE) && (b2 >= 0x40 && b2 <= 0xFE && b2 != 0x7F)) {
            ++gbk_pairs;
        }
    }
    if (sjis_pairs > gbk_pairs && sjis_pairs >= 2) return TextEncoding::ShiftJIS;
    if (gbk_pairs >= 2) return TextEncoding::GBK;
    return TextEncoding::Windows1252;
}

std::wstring DecodeToWide(const uint8_t* data, size_t len, TextEncoding enc) {
    if (!data || len == 0 || enc == TextEncoding::Binary) return {};
    switch (enc) {
        case TextEncoding::UTF8_BOM:
            if (len >= 3) { data += 3; len -= 3; }
            return Utf8ToWide(std::string(reinterpret_cast<const char*>(data), len));
        case TextEncoding::UTF8:
        case TextEncoding::ASCII:
            return Utf8ToWide(std::string(reinterpret_cast<const char*>(data), len));
        case TextEncoding::UTF16_LE: {
            size_t offset = (len >= 2 && data[0] == 0xFF && data[1] == 0xFE) ? 2 : 0;
            std::wstring out;
            out.reserve((len - offset) / 2);
            for (size_t i = offset; i + 1 < len; i += 2) {
                uint16_t u = static_cast<uint16_t>(data[i]) |
                             (static_cast<uint16_t>(data[i + 1]) << 8);
                out.push_back(static_cast<wchar_t>(u));
            }
            return out;
        }
        case TextEncoding::UTF16_BE: {
            size_t offset = (len >= 2 && data[0] == 0xFE && data[1] == 0xFF) ? 2 : 0;
            std::wstring out;
            out.reserve((len - offset) / 2);
            for (size_t i = offset; i + 1 < len; i += 2) {
                uint16_t u = (static_cast<uint16_t>(data[i]) << 8) |
                             static_cast<uint16_t>(data[i + 1]);
                out.push_back(static_cast<wchar_t>(u));
            }
            return out;
        }
        default: {
            // Fallback Latin-1 / Windows-1252 single-byte widening
            std::wstring out;
            out.reserve(len);
            for (size_t i = 0; i < len; ++i) {
                out.push_back(static_cast<wchar_t>(data[i]));
            }
            return out;
        }
    }
}

bool LoadTextPreviewFile(const std::wstring& file_path,
                         size_t max_bytes,
                         size_t max_lines,
                         TextPreviewResult& out) {
    out = TextPreviewResult{};
#ifdef _WIN32
    FILE* f = _wfopen(file_path.c_str(), L"rb");
#else
    FILE* f = std::fopen(WideToUtf8(file_path).c_str(), "rb");
#endif
    if (!f) return false;

    std::vector<uint8_t> buf(max_bytes + 1);
    size_t n = std::fread(buf.data(), 1, max_bytes + 1, f);
    std::fclose(f);

    out.truncated = (n > max_bytes);
    if (n > max_bytes) n = max_bytes;
    out.bytes_read = n;
    out.encoding = DetectTextEncoding(buf.data(), n);
    if (out.encoding == TextEncoding::Binary) return false;

    std::wstring full = DecodeToWide(buf.data(), n, out.encoding);
    if (max_lines > 0) {
        size_t lines = 0;
        size_t cut = full.size();
        for (size_t i = 0; i < full.size(); ++i) {
            if (full[i] == L'\n') {
                ++lines;
                if (lines >= max_lines) {
                    cut = i;
                    out.truncated = true;
                    break;
                }
            }
        }
        full.resize(cut);
    }
    out.text = std::move(full);
    return true;
}

} // namespace qt
