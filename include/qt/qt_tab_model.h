// QTTabBar Native Tab State Machine & Session Model
// Handles tab lifecycle, per-tab travel history, locking, cloning, ambiguous
// disambiguation, MRU switching, closed-tab restore, sorting, and live filtering.

#pragma once

#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <vector>
#include "qt_enums.h"

namespace qt {

struct TabHistoryEntry {
    std::wstring path;
    std::wstring title;
    int32_t      scroll_y = 0;
};

struct TabEntry {
    uint64_t                   id              = 0;
    std::wstring               path;
    std::wstring               title;           // Base folder name
    std::wstring               display_title;   // May include parent suffix if ambiguous
    std::wstring               alias;           // Optional user-assigned custom title
    bool                       locked          = false;
    int32_t                    scroll_y        = 0;
    uint64_t                   last_active_seq = 0;

    std::vector<TabHistoryEntry> history;
    int32_t                      history_index = -1;

    std::wstring EffectiveTitle() const {
        if (!alias.empty()) return alias;
        if (!display_title.empty()) return display_title;
        return title;
    }
    bool CanGoBack() const { return history_index > 0; }
    bool CanGoForward() const {
        return history_index >= 0 &&
               static_cast<size_t>(history_index + 1) < history.size();
    }
};

struct RecentEntry {
    std::wstring path;
    std::wstring title;
    uint64_t     timestamp = 0;
};

class TabBarModel {
public:
    TabBarModel();

    // Open a tab at `path`. Respects `never_open_same`, `new_tab_position`, `activate_new_tab`.
    // Returns index of opened or reused tab.
    size_t OpenTab(const std::wstring& path,
                   TabPos pos_policy = TabPos::Rightmost,
                   bool activate = true,
                   bool never_open_same = true,
                   bool locked = false);

    // Navigate the active tab (pushes travel history; if locked, opens a new tab instead).
    size_t NavigateActive(const std::wstring& path,
                          TabPos locked_open_pos = TabPos::Right,
                          bool activate = true);

    // Per-tab travel history.
    bool GoBack(size_t index);
    bool GoForward(size_t index);
    bool GoFirst(size_t index);
    bool GoLast(size_t index);
    bool GoUpOneLevel(size_t index);

    // Activation & switching.
    bool ActivateTab(size_t index);
    bool ActivateNext();
    bool ActivatePrevious();
    bool ActivateFirst();
    bool ActivateLast();
    bool SwitchToLastActivated();

    // Closing & restoring.
    bool CloseTab(size_t index, TabPos next_policy = TabPos::LastActive, bool force_locked = false);
    size_t CloseAllBut(size_t keep_index, bool force_locked = false);
    size_t CloseLeft(size_t pivot_index, bool force_locked = false);
    size_t CloseRight(size_t pivot_index, bool force_locked = false);
    bool RestoreLastClosed(TabPos pos_policy = TabPos::Rightmost);

    // Cloning, locking, renaming, reordering, sorting.
    size_t CloneTab(size_t index, bool activate = true);
    bool ToggleLock(size_t index);
    void SetAllLocked(bool locked);
    bool SetAlias(size_t index, const std::wstring& alias);
    bool MoveTab(size_t from_index, size_t to_index);
    void SortByName();
    void SortByPath();
    void SortByLastActivated();

    // Ambiguous tab disambiguation (e.g. "src (app)" vs "src (lib)").
    void UpdateAmbiguousTitles(bool enabled, bool show_drive_letters = false);

    // Closed-tab & recent-file MRU lists.
    void SetClosedHistoryCapacity(size_t cap);
    void SetRecentFilesCapacity(size_t cap);
    void RecordRecentFile(const std::wstring& path);
    const std::deque<RecentEntry>& ClosedTabs() const { return closed_tabs_; }
    const std::deque<RecentEntry>& RecentFiles() const { return recent_files_; }
    void ClearClosedTabs() { closed_tabs_.clear(); }
    void ClearRecentFiles() { recent_files_.clear(); }

    // Session save/restore (semicolon-delimited format compatible with QTTabBar).
    std::wstring SerializeSession(bool locked_only = false) const;
    size_t RestoreSession(const std::wstring& serialized, bool activate_first = true);

    // Live filter query (returns matching tab indices).
    std::vector<size_t> FilterTabs(const std::wstring& query) const;

    // Accessors.
    const std::vector<TabEntry>& Tabs() const { return tabs_; }
    size_t Count() const { return tabs_.size(); }
    size_t ActiveIndex() const { return active_index_; }
    const TabEntry* ActiveTab() const;
    TabEntry* ActiveTabMut();
    const TabEntry* TabAt(size_t index) const;
    TabEntry* TabAtMut(size_t index);

    // Path helpers.
    static std::wstring ExtractFolderName(const std::wstring& path);
    static std::wstring ExtractParentPath(const std::wstring& path);
    static std::wstring NormalizePath(const std::wstring& path);
    static bool PathsEqualCI(const std::wstring& a, const std::wstring& b);

private:
    size_t ComputeInsertIndex(TabPos policy) const;
    size_t ComputeNextAfterClosed(size_t closed_idx, TabPos policy) const;
    void RecordClosedTab(const TabEntry& tab);

    std::vector<TabEntry>   tabs_;
    size_t                  active_index_     = 0;
    uint64_t                next_id_          = 1;
    uint64_t                activation_clock_ = 1;
    std::deque<RecentEntry> closed_tabs_;
    std::deque<RecentEntry> recent_files_;
    size_t                  closed_capacity_  = 15;
    size_t                  recent_capacity_  = 15;
};

} // namespace qt
