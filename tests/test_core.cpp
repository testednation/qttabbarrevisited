// QTTabBar Native C++20 Comprehensive Unit Test Suite
// Runs natively on Linux AND Windows (x64 & x86).

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "qt/qt_version.h"
#include "qt/qt_enums.h"
#include "qt/qt_config.h"
#include "qt/qt_tab_model.h"
#include "qt/qt_groups.h"
#include "qt/qt_apps.h"
#include "qt/qt_i18n.h"
#include "qt/qt_encoding.h"
#include "qt/qt_hash.h"
#include "qt/qt_log.h"

namespace {

int g_passed = 0;
int g_failed = 0;

#define EXPECT_TRUE(cond) do { \
    if (cond) { ++g_passed; } \
    else { ++g_failed; std::fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

#define EXPECT_EQ(a, b) do { \
    auto _a = (a); auto _b = (b); \
    if (_a == _b) { ++g_passed; } \
    else { ++g_failed; std::fprintf(stderr, "FAIL [%s:%d]: %s != %s\n", __FILE__, __LINE__, #a, #b); } \
} while (0)

void TestEnumContracts() {
    using namespace qt;
    // Exact parity with QTTabBar.Tests/EnumContractTests.cs
    EXPECT_EQ(0,  static_cast<int>(BindAction::GoBack));
    EXPECT_EQ(1,  static_cast<int>(BindAction::GoForward));
    EXPECT_EQ(2,  static_cast<int>(BindAction::GoFirst));
    EXPECT_EQ(3,  static_cast<int>(BindAction::GoLast));
    EXPECT_EQ(4,  static_cast<int>(BindAction::NextTab));
    EXPECT_EQ(5,  static_cast<int>(BindAction::PreviousTab));
    EXPECT_EQ(6,  static_cast<int>(BindAction::FirstTab));
    EXPECT_EQ(7,  static_cast<int>(BindAction::LastTab));
    EXPECT_EQ(8,  static_cast<int>(BindAction::SwitchToLastActivated));
    EXPECT_EQ(9,  static_cast<int>(BindAction::NewTab));
    EXPECT_EQ(10, static_cast<int>(BindAction::NewWindow));
    EXPECT_EQ(11, static_cast<int>(BindAction::MergeWindows));
    EXPECT_EQ(12, static_cast<int>(BindAction::CloseCurrent));
    EXPECT_EQ(13, static_cast<int>(BindAction::CloseAllButCurrent));
    EXPECT_EQ(14, static_cast<int>(BindAction::CloseLeft));
    EXPECT_EQ(15, static_cast<int>(BindAction::CloseRight));
    EXPECT_EQ(16, static_cast<int>(BindAction::CloseWindow));
    EXPECT_EQ(17, static_cast<int>(BindAction::RestoreLastClosed));
    EXPECT_EQ(18, static_cast<int>(BindAction::CloneCurrent));
    EXPECT_EQ(19, static_cast<int>(BindAction::TearOffCurrent));
    EXPECT_EQ(20, static_cast<int>(BindAction::LockCurrent));
    EXPECT_EQ(50, static_cast<int>(BindAction::KEYBOARD_ACTION_COUNT));
    EXPECT_EQ(1000, static_cast<int>(BindAction::Nothing));

    // MouseChord bitmask flags
    EXPECT_EQ(0u,   static_cast<uint32_t>(MouseChord::None));
    EXPECT_EQ(1u,   static_cast<uint32_t>(MouseChord::Shift));
    EXPECT_EQ(2u,   static_cast<uint32_t>(MouseChord::Ctrl));
    EXPECT_EQ(4u,   static_cast<uint32_t>(MouseChord::Alt));
    EXPECT_EQ(8u,   static_cast<uint32_t>(MouseChord::Left));
    EXPECT_EQ(16u,  static_cast<uint32_t>(MouseChord::Right));
    EXPECT_EQ(32u,  static_cast<uint32_t>(MouseChord::Middle));
    EXPECT_EQ(64u,  static_cast<uint32_t>(MouseChord::Double));
    EXPECT_EQ(128u, static_cast<uint32_t>(MouseChord::X1));
    EXPECT_EQ(256u, static_cast<uint32_t>(MouseChord::X2));

    MouseChord combo = MouseChord::Ctrl | MouseChord::Shift;
    EXPECT_EQ(3u, static_cast<uint32_t>(combo));
    EXPECT_TRUE(HasFlag(combo, MouseChord::Ctrl));
    EXPECT_TRUE(HasFlag(combo, MouseChord::Shift));
    EXPECT_TRUE(!HasFlag(combo, MouseChord::Alt));
}

void TestConfigPersistenceAndValidation() {
    using namespace qt;
    Config cfg;
    cfg.window.capture_new_windows = false;
    cfg.tabs.new_tab_position = TabPos::Left;
    cfg.tips.preview_max_width = 99999; // should clamp to 1920
    cfg.skin.tab_height = 5;            // should clamp to 16
    cfg.misc.tab_history_count = 999;   // should clamp to 50
    cfg.Validate();

    EXPECT_EQ(1920, cfg.tips.preview_max_width);
    EXPECT_EQ(16, cfg.skin.tab_height);
    EXPECT_EQ(50, cfg.misc.tab_history_count);

    std::string json = SerializeConfigJson(cfg);
    Config loaded;
    EXPECT_TRUE(DeserializeConfigJson(json, loaded));
    EXPECT_EQ(false, loaded.window.capture_new_windows);
    EXPECT_EQ(static_cast<int>(TabPos::Left), static_cast<int>(loaded.tabs.new_tab_position));
    EXPECT_EQ(1920, loaded.tips.preview_max_width);
    EXPECT_EQ(16, loaded.skin.tab_height);
    EXPECT_EQ(50, loaded.misc.tab_history_count);

    // Night mode switch
    cfg.skin.SwitchNightMode(true);
    EXPECT_EQ(0x20, cfg.skin.rebar_color.r);
    cfg.skin.SwitchNightMode(false);
    EXPECT_EQ(0xF3, cfg.skin.rebar_color.r);

    // Default mouse lookup
    EXPECT_EQ(static_cast<int>(BindAction::UpOneLevel),
              static_cast<int>(cfg.mouse.Lookup(MouseTarget::ExplorerBackground, MouseChord::Double)));
    EXPECT_EQ(static_cast<int>(BindAction::OpenCmd),
              static_cast<int>(cfg.mouse.Lookup(MouseTarget::ExplorerBackground, MouseChord::Ctrl | MouseChord::Double)));

    // Default keyboard shortcut lookup (Ctrl+T -> NewTab)
    BindAction act = BindAction::Nothing;
    EXPECT_TRUE(cfg.keys.LookupAction('T' | 0x00020000, act));
    EXPECT_EQ(static_cast<int>(BindAction::NewTab), static_cast<int>(act));
}

void TestTabBarModel() {
    using namespace qt;
    TabBarModel m;
    EXPECT_EQ(0u, m.Count());

    m.OpenTab(L"C:\\Users\\Alice\\src", TabPos::Rightmost, true, true, false);
    m.OpenTab(L"D:\\Work\\App\\src", TabPos::Rightmost, true, true, false);
    m.OpenTab(L"C:\\Windows\\System32", TabPos::Rightmost, false, true, true);
    EXPECT_EQ(3u, m.Count());
    EXPECT_EQ(1u, m.ActiveIndex());

    // NeverOpenSame deduplication
    size_t dup = m.OpenTab(L"c:/users/alice/src/", TabPos::Rightmost, true, true, false);
    EXPECT_EQ(0u, dup);
    EXPECT_EQ(3u, m.Count());

    // Ambiguous tab disambiguation ("src (Alice)" vs "src (App)")
    m.UpdateAmbiguousTitles(true, false);
    EXPECT_TRUE(m.TabAt(0)->EffectiveTitle() == L"src (Alice)");
    EXPECT_TRUE(m.TabAt(1)->EffectiveTitle() == L"src (App)");

    // Navigation & Travel History
    m.NavigateActive(L"C:\\Users\\Alice\\src\\core");
    EXPECT_TRUE(m.ActiveTab()->path == L"C:\\Users\\Alice\\src\\core");
    EXPECT_TRUE(m.ActiveTab()->CanGoBack());
    EXPECT_TRUE(m.GoBack(0));
    EXPECT_TRUE(m.ActiveTab()->path == L"C:\\Users\\Alice\\src");
    EXPECT_TRUE(m.GoForward(0));
    EXPECT_TRUE(m.ActiveTab()->path == L"C:\\Users\\Alice\\src\\core");

    // Locked tab navigation opens new tab instead of overwriting
    m.ActivateTab(2); // System32 (locked)
    size_t opened = m.NavigateActive(L"C:\\Windows\\Fonts");
    EXPECT_EQ(4u, m.Count());
    EXPECT_EQ(3u, opened);
    EXPECT_TRUE(m.TabAt(2)->path == L"C:\\Windows\\System32");

    // Closing respects lock
    EXPECT_TRUE(!m.CloseTab(2, TabPos::LastActive, false));
    EXPECT_EQ(4u, m.Count());
    EXPECT_TRUE(m.CloseTab(3, TabPos::LastActive, false));
    EXPECT_EQ(3u, m.Count());
    EXPECT_EQ(1u, m.ClosedTabs().size());

    // Restore closed tab
    EXPECT_TRUE(m.RestoreLastClosed());
    EXPECT_EQ(4u, m.Count());
    EXPECT_TRUE(m.ActiveTab()->path == L"C:\\Windows\\Fonts");

    // Session serialization & restore
    std::wstring sess = m.SerializeSession(false);
    TabBarModel m2;
    EXPECT_EQ(4u, m2.RestoreSession(sess));
    EXPECT_TRUE(m2.TabAt(2)->locked);

    std::wstring locked_only = m.SerializeSession(true);
    TabBarModel m3;
    EXPECT_EQ(1u, m3.RestoreSession(locked_only));
    EXPECT_TRUE(m3.TabAt(0)->path == L"C:\\Windows\\System32");

    // Sort & Filter
    m.SortByName();
    auto filtered = m.FilterTabs(L"system32");
    EXPECT_EQ(1u, filtered.size());
}

void TestGroupsAndApps() {
    using namespace qt;
    auto& gm = GroupsManager::Instance();
    gm.Clear();
    EXPECT_TRUE(gm.AddGroup(L"Dev", {L"C:\\Proj\\A", L"C:\\Proj\\B"}, 0, true));
    EXPECT_TRUE(!gm.AddGroup(L"Dev", {L"C:\\Other"})); // duplicate rejected
    EXPECT_TRUE(gm.AppendPathToGroup(L"Dev", L"C:\\Proj\\C"));
    const TabGroup* g = gm.FindGroup(L"Dev");
    EXPECT_TRUE(g != nullptr && g->paths.size() == 3 && g->startup);
    EXPECT_TRUE(gm.RemoveGroup(L"Dev"));
    EXPECT_TRUE(gm.FindGroup(L"Dev") == nullptr);

    // Apps variable substitution
    UserApp app;
    app.name        = L"Editor";
    app.path        = L"code.exe";
    app.args        = L"--dir %cd% --files %f% --all %s% --cur %c%";
    app.working_dir = L"%cd%";

    AppExecContext ctx;
    ctx.current_dir    = L"C:\\Repo\\";
    ctx.selected_files = {L"C:\\Repo\\a.cpp", L"C:\\Repo\\b.h"};
    ctx.selected_dirs  = {L"C:\\Repo\\sub\\"};

    ExpandedCommand ec = AppsManager::ExpandVariables(app, ctx);
    EXPECT_TRUE(ec.args.find(L"\"C:\\Repo\\sub\"") != std::wstring::npos);
    EXPECT_TRUE(ec.args.find(L"\"C:\\Repo\\a.cpp\" \"C:\\Repo\\b.h\"") != std::wstring::npos);
    EXPECT_TRUE(ec.working_dir == L"C:\\Repo\\sub");
}

void TestLocalizationPacks() {
    using namespace qt;
    const wchar_t* packs[] = {
        L"Translations/Lng_QTTabBar_en.xml",
        L"Translations/Lng_QTTabBar_zh.xml",
        L"Translations/Lng_QTTabBar_de.xml",
        L"Translations/Lng_QTTabBar_es.xml",
        L"Translations/Lng_QTTabBar_fr_FR.xml",
        L"Translations/Lng_QTTabBar_br.xml",
        L"Translations/Lng_QTTabBar_ru.xml",
        L"Translations/Lng_QTTabBar_tr.xml",
    };
    for (const wchar_t* p : packs) {
        auto& loc = Localization::Instance();
        loc.ResetToEnglish();
        if (loc.LoadXmlFile(p)) {
            EXPECT_TRUE(loc.SectionCount() >= 5);
            EXPECT_TRUE(!loc.Get("ButtonBar_BtnName", 1).empty());
        }
    }
    Localization::Instance().ResetToEnglish();
    EXPECT_TRUE(Localization::Instance().Get("ButtonBar_BtnName", 3) == L"Groups");
}

void TestEncodingDetection() {
    using namespace qt;
    const uint8_t ascii[] = {'H','e','l','l','o','\n'};
    EXPECT_EQ(static_cast<int>(TextEncoding::ASCII),
              static_cast<int>(DetectTextEncoding(ascii, sizeof(ascii))));

    const uint8_t utf8_bom[] = {0xEF, 0xBB, 0xBF, 'O', 'K'};
    EXPECT_EQ(static_cast<int>(TextEncoding::UTF8_BOM),
              static_cast<int>(DetectTextEncoding(utf8_bom, sizeof(utf8_bom))));
    EXPECT_TRUE(DecodeToWide(utf8_bom, sizeof(utf8_bom), TextEncoding::UTF8_BOM) == L"OK");

    const uint8_t utf8_cjk[] = {0xE4, 0xB8, 0xAD, 0xE6, 0x96, 0x87}; // "中文"
    EXPECT_EQ(static_cast<int>(TextEncoding::UTF8),
              static_cast<int>(DetectTextEncoding(utf8_cjk, sizeof(utf8_cjk))));

    const uint8_t utf16_le[] = {0xFF, 0xFE, 'A', 0x00, 'B', 0x00};
    EXPECT_EQ(static_cast<int>(TextEncoding::UTF16_LE),
              static_cast<int>(DetectTextEncoding(utf16_le, sizeof(utf16_le))));
    EXPECT_TRUE(DecodeToWide(utf16_le, sizeof(utf16_le), TextEncoding::UTF16_LE) == L"AB");

    const uint8_t bin[] = {0x7F, 'E', 'L', 'F', 0x02, 0x01, 0x00, 0x00, 0x03, 0x00};
    EXPECT_EQ(static_cast<int>(TextEncoding::Binary),
              static_cast<int>(DetectTextEncoding(bin, sizeof(bin))));
}

void TestCryptoHashing() {
    using namespace qt;
    // RFC 1321 MD5 test vectors
    EXPECT_EQ(std::string("d41d8cd98f00b204e9800998ecf8427e"),
              ComputeStringHash(HashAlgorithm::MD5, ""));
    EXPECT_EQ(std::string("900150983cd24fb0d6963f7d28e17f72"),
              ComputeStringHash(HashAlgorithm::MD5, "abc"));

    // FIPS 180-4 SHA-1 test vectors
    EXPECT_EQ(std::string("da39a3ee5e6b4b0d3255bfef95601890afd80709"),
              ComputeStringHash(HashAlgorithm::SHA1, ""));
    EXPECT_EQ(std::string("a9993e364706816aba3e25717850c26c9cd0d89d"),
              ComputeStringHash(HashAlgorithm::SHA1, "abc"));

    // FIPS 180-4 SHA-256 test vectors
    EXPECT_EQ(std::string("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"),
              ComputeStringHash(HashAlgorithm::SHA256, ""));
    EXPECT_EQ(std::string("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"),
              ComputeStringHash(HashAlgorithm::SHA256, "abc"));

    // FIPS 180-4 SHA-512 test vectors
    EXPECT_EQ(std::string("cf83e1357eefb8bdf1542850d66d8007d620e4050b5715dc83f4a921d36ce9ce"
                          "47d0d13c5d85f2b0ff8318d2877eec2f63b931bd47417a81a538327af927da3e"),
              ComputeStringHash(HashAlgorithm::SHA512, ""));
    EXPECT_EQ(std::string("ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a"
                          "2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f"),
              ComputeStringHash(HashAlgorithm::SHA512, "abc"));

    // Streaming file hash & cancellation
    const std::string tmp = "qt_hash_test_tmp.bin";
    {
        std::ofstream ofs(tmp, std::ios::binary);
        ofs << "abc";
    }
    auto r = ComputeFileHash(HashAlgorithm::SHA256, Utf8ToWide(tmp));
    EXPECT_TRUE(r.ok);
    EXPECT_EQ(std::string("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"), r.hex_lower);

    auto rc = ComputeFileHash(HashAlgorithm::SHA256, Utf8ToWide(tmp),
                              [](uint64_t, uint64_t) { return false; });
    EXPECT_TRUE(rc.cancelled && !rc.ok);
    std::remove(tmp.c_str());
}

} // namespace

int main() {
    TestEnumContracts();
    TestConfigPersistenceAndValidation();
    TestTabBarModel();
    TestGroupsAndApps();
    TestLocalizationPacks();
    TestEncodingDetection();
    TestCryptoHashing();

    std::printf("QTTabBar Native C++ Tests: %d passed, %d failed\n", g_passed, g_failed);
    return (g_failed == 0) ? 0 : 1;
}
