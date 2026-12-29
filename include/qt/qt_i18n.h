// QTTabBar Native Localization Engine
// Built-in English catalog + zero-dependency parser for Translations/Lng_QTTabBar_*.xml.

#pragma once

#include <map>
#include <string>
#include <vector>

namespace qt {

class Localization {
public:
    static Localization& Instance();

    // Load a QTTabBar XML language pack file (UTF-8).
    bool LoadXmlFile(const std::wstring& file_path);
    // Load from in-memory UTF-8 XML string (useful for unit tests).
    bool LoadXmlString(const std::string& utf8_xml);
    // Reset to built-in English defaults.
    void ResetToEnglish();

    // Retrieve localized string by section & index (with fallback).
    std::wstring Get(const std::string& section, size_t index,
                     const wchar_t* fallback = L"") const;

    const std::wstring& LanguageName() const { return language_name_; }
    const std::wstring& Author() const { return author_; }
    size_t SectionCount() const { return sections_.size(); }

private:
    Localization();
    void PopulateDefaults();

    std::wstring language_name_ = L"en_US";
    std::wstring author_        = L"QTTabBar";
    std::map<std::string, std::vector<std::wstring>> sections_;
};

} // namespace qt
