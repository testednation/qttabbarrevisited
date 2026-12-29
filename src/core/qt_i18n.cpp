// QTTabBar Native Localization Engine Implementation

#include "qt/qt_i18n.h"
#include "qt/qt_log.h"
#include <cstdint>
#include <cstdio>
#include <sstream>

namespace qt {

Localization& Localization::Instance() {
    static Localization inst;
    return inst;
}

Localization::Localization() {
    PopulateDefaults();
}

void Localization::ResetToEnglish() {
    sections_.clear();
    language_name_ = L"en_US";
    author_        = L"QTTabBar";
    PopulateDefaults();
}

void Localization::PopulateDefaults() {
    sections_["ButtonBar_BtnName"] = {
        L"Separator", L"Back", L"Forward", L"Groups", L"Recent Tabs",
        L"Applications", L"New Window", L"Clone", L"Lock", L"Copy Tools",
        L"TopMost", L"Close", L"Close Others", L"Close Window", L"Close Left",
        L"Close Right", L"Up One Level", L"Refresh", L"Search", L"Opacity",
        L"Filter", L"Options"
    };
    sections_["TabBar_Menu"] = {
        L"Close", L"Close Others", L"Close Left", L"Close Right",
        L"Lock", L"Clone This", L"Tear Off", L"Copy Path",
        L"Properties", L"Add to Group...", L"Rename Tab...", L"Subfolder Menu"
    };
    sections_["Options_Categories"] = {
        L"Window", L"Tabs", L"Tweaks", L"Tooltips", L"General",
        L"Appearance", L"Mouse", L"Keys", L"Groups", L"Apps",
        L"Button Bar", L"Plugins", L"Language", L"About"
    };
}

bool Localization::LoadXmlFile(const std::wstring& file_path) {
#ifdef _WIN32
    FILE* f = _wfopen(file_path.c_str(), L"rb");
#else
    FILE* f = std::fopen(WideToUtf8(file_path).c_str(), "rb");
#endif
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    long sz = std::ftell(f);
    if (sz <= 0 || sz > 4 * 1024 * 1024) {
        std::fclose(f);
        return false;
    }
    std::rewind(f);
    std::string data(static_cast<size_t>(sz), '\0');
    size_t n = std::fread(&data[0], 1, static_cast<size_t>(sz), f);
    std::fclose(f);
    data.resize(n);
    return LoadXmlString(data);
}

bool Localization::LoadXmlString(const std::string& utf8_xml) {
    size_t pos = 0;
    // Skip UTF-8 BOM
    if (utf8_xml.size() >= 3 &&
        static_cast<uint8_t>(utf8_xml[0]) == 0xEF &&
        static_cast<uint8_t>(utf8_xml[1]) == 0xBB &&
        static_cast<uint8_t>(utf8_xml[2]) == 0xBF) {
        pos = 3;
    }

    size_t root_pos = utf8_xml.find("<root>", pos);
    if (root_pos == std::string::npos) return false;
    pos = root_pos + 6;

    size_t loaded_sections = 0;
    while (pos < utf8_xml.size()) {
        size_t lt = utf8_xml.find('<', pos);
        if (lt == std::string::npos) break;
        // Skip XML comments <!-- ... -->
        if (utf8_xml.compare(lt, 4, "<!--") == 0) {
            size_t end_cmt = utf8_xml.find("-->", lt + 4);
            if (end_cmt == std::string::npos) break;
            pos = end_cmt + 3;
            continue;
        }
        // End of root
        if (utf8_xml.compare(lt, 7, "</root>") == 0) break;
        if (lt + 1 < utf8_xml.size() && utf8_xml[lt + 1] == '/') {
            size_t gt = utf8_xml.find('>', lt + 2);
            pos = (gt == std::string::npos) ? utf8_xml.size() : gt + 1;
            continue;
        }
        size_t gt = utf8_xml.find('>', lt + 1);
        if (gt == std::string::npos) break;
        std::string tag = utf8_xml.substr(lt + 1, gt - lt - 1);
        std::string close_tag = "</" + tag + ">";
        size_t end_tag = utf8_xml.find(close_tag, gt + 1);
        if (end_tag == std::string::npos) {
            pos = gt + 1;
            continue;
        }

        std::string body = utf8_xml.substr(gt + 1, end_tag - (gt + 1));
        std::istringstream iss(body);
        std::string line;
        std::vector<std::wstring> lines;
        while (std::getline(iss, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            // Skip leading/trailing empty boundary lines created by XML formatting
            if (lines.empty() && line.empty()) continue;
            lines.push_back(Utf8ToWide(line));
        }
        while (!lines.empty() && lines.back().empty()) lines.pop_back();

        if (tag == "Language" && !lines.empty()) {
            language_name_ = lines[0];
        } else if (tag == "Author" && !lines.empty()) {
            author_ = lines[0];
        } else if (!tag.empty() && !lines.empty()) {
            sections_[tag] = std::move(lines);
            ++loaded_sections;
        }

        pos = end_tag + close_tag.size();
    }
    return loaded_sections > 0;
}

std::wstring Localization::Get(const std::string& section, size_t index,
                               const wchar_t* fallback) const {
    auto it = sections_.find(section);
    if (it != sections_.end() && index < it->second.size()) {
        return it->second[index];
    }
    return fallback ? std::wstring(fallback) : std::wstring();
}

} // namespace qt
