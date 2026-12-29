// QTTabBar Native Tab State Machine Implementation

#include "qt/qt_tab_model.h"
#include "qt/qt_log.h"
#include <algorithm>
#include <ctime>
#include <map>

namespace qt {

TabBarModel::TabBarModel() = default;

std::wstring TabBarModel::NormalizePath(const std::wstring& path) {
    std::wstring p = TrimW(path);
    for (wchar_t& c : p) {
        if (c == L'/') c = L'\\';
    }
    // Keep root slash for drive roots like "C:\"
    while (p.size() > 3 && p.back() == L'\\') {
        p.pop_back();
    }
    if (p.size() == 2 && p[1] == L':') {
        p.push_back(L'\\');
    }
    return p;
}

bool TabBarModel::PathsEqualCI(const std::wstring& a, const std::wstring& b) {
    return ToLowerW(NormalizePath(a)) == ToLowerW(NormalizePath(b));
}

std::wstring TabBarModel::ExtractFolderName(const std::wstring& path) {
    std::wstring p = NormalizePath(path);
    if (p.empty()) return L"This PC";
    if (p.rfind(L"::{", 0) == 0) {
        if (p.find(L"20D04FE0") != std::wstring::npos) return L"This PC";
        if (p.find(L"645FF040") != std::wstring::npos) return L"Recycle Bin";
        return p;
    }
    if (p.size() == 3 && p[1] == L':' && p[2] == L'\\') {
        return std::wstring(L"Local Disk (") + p.substr(0, 2) + L")";
    }
    size_t pos = p.find_last_of(L'\\');
    if (pos == std::wstring::npos || pos + 1 >= p.size()) return p;
    return p.substr(pos + 1);
}

std::wstring TabBarModel::ExtractParentPath(const std::wstring& path) {
    std::wstring p = NormalizePath(path);
    if (p.size() <= 3 && p.size() >= 2 && p[1] == L':') {
        return L"::{20D04FE0-3AEA-1069-A2D8-08002B30309D}";
    }
    size_t pos = p.find_last_of(L'\\');
    if (pos == std::wstring::npos) return L"";
    if (pos <= 2 && p.size() >= 2 && p[1] == L':') {
        return p.substr(0, 3);
    }
    return p.substr(0, pos);
}

size_t TabBarModel::ComputeInsertIndex(TabPos policy) const {
    if (tabs_.empty()) return 0;
    switch (policy) {
        case TabPos::Leftmost:  return 0;
        case TabPos::Left:      return active_index_;
        case TabPos::Right:     return std::min(active_index_ + 1, tabs_.size());
        case TabPos::Rightmost:
        case TabPos::LastActive:
        default:                return tabs_.size();
    }
}

size_t TabBarModel::ComputeNextAfterClosed(size_t closed_idx, TabPos policy) const {
    if (tabs_.empty()) return 0;
    switch (policy) {
        case TabPos::Leftmost: return 0;
        case TabPos::Rightmost: return tabs_.size() - 1;
        case TabPos::Left:
            return (closed_idx > 0) ? (closed_idx - 1) : 0;
        case TabPos::Right:
            return std::min(closed_idx, tabs_.size() - 1);
        case TabPos::LastActive:
        default: {
            size_t best = 0;
            uint64_t best_seq = 0;
            for (size_t i = 0; i < tabs_.size(); ++i) {
                if (tabs_[i].last_active_seq > best_seq) {
                    best_seq = tabs_[i].last_active_seq;
                    best = i;
                }
            }
            return best;
        }
    }
}

void TabBarModel::RecordClosedTab(const TabEntry& tab) {
    RecentEntry entry;
    entry.path      = tab.path;
    entry.title     = tab.EffectiveTitle();
    entry.timestamp = static_cast<uint64_t>(std::time(nullptr));
    // Remove older duplicate of same path
    closed_tabs_.erase(
        std::remove_if(closed_tabs_.begin(), closed_tabs_.end(),
                       [&](const RecentEntry& r) { return PathsEqualCI(r.path, entry.path); }),
        closed_tabs_.end());
    closed_tabs_.push_front(std::move(entry));
    while (closed_tabs_.size() > closed_capacity_) {
        closed_tabs_.pop_back();
    }
}

size_t TabBarModel::OpenTab(const std::wstring& path,
                            TabPos pos_policy,
                            bool activate,
                            bool never_open_same,
                            bool locked) {
    std::wstring norm = NormalizePath(path);
    if (never_open_same) {
        for (size_t i = 0; i < tabs_.size(); ++i) {
            if (PathsEqualCI(tabs_[i].path, norm)) {
                if (activate) ActivateTab(i);
                return i;
            }
        }
    }

    TabEntry entry;
    entry.id     = next_id_++;
    entry.path   = norm;
    entry.title  = ExtractFolderName(norm);
    entry.locked = locked;
    entry.history.push_back(TabHistoryEntry{norm, entry.title, 0});
    entry.history_index = 0;

    size_t insert_idx = ComputeInsertIndex(pos_policy);
    tabs_.insert(tabs_.begin() + static_cast<ptrdiff_t>(insert_idx), std::move(entry));

    if (tabs_.size() == 1) {
        active_index_ = 0;
        tabs_[0].last_active_seq = ++activation_clock_;
    } else if (activate) {
        active_index_ = insert_idx;
        tabs_[active_index_].last_active_seq = ++activation_clock_;
    } else if (insert_idx <= active_index_) {
        ++active_index_;
    }

    return insert_idx;
}

size_t TabBarModel::NavigateActive(const std::wstring& path,
                                   TabPos locked_open_pos,
                                   bool activate) {
    if (tabs_.empty()) {
        return OpenTab(path, TabPos::Rightmost, true, false, false);
    }
    TabEntry& cur = tabs_[active_index_];
    std::wstring norm = NormalizePath(path);
    if (PathsEqualCI(cur.path, norm)) return active_index_;

    if (cur.locked) {
        return OpenTab(norm, locked_open_pos, activate, false, false);
    }

    // Truncate forward stack
    if (cur.history_index >= 0 &&
        static_cast<size_t>(cur.history_index + 1) < cur.history.size()) {
        cur.history.resize(static_cast<size_t>(cur.history_index + 1));
    }
    cur.path  = norm;
    cur.title = ExtractFolderName(norm);
    cur.display_title.clear();
    cur.scroll_y = 0;
    cur.history.push_back(TabHistoryEntry{norm, cur.title, 0});
    cur.history_index = static_cast<int32_t>(cur.history.size()) - 1;
    return active_index_;
}

bool TabBarModel::GoBack(size_t index) {
    if (index >= tabs_.size() || !tabs_[index].CanGoBack()) return false;
    TabEntry& t = tabs_[index];
    t.history[static_cast<size_t>(t.history_index)].scroll_y = t.scroll_y;
    --t.history_index;
    const auto& h = t.history[static_cast<size_t>(t.history_index)];
    t.path     = h.path;
    t.title    = h.title;
    t.scroll_y = h.scroll_y;
    return true;
}

bool TabBarModel::GoForward(size_t index) {
    if (index >= tabs_.size() || !tabs_[index].CanGoForward()) return false;
    TabEntry& t = tabs_[index];
    t.history[static_cast<size_t>(t.history_index)].scroll_y = t.scroll_y;
    ++t.history_index;
    const auto& h = t.history[static_cast<size_t>(t.history_index)];
    t.path     = h.path;
    t.title    = h.title;
    t.scroll_y = h.scroll_y;
    return true;
}

bool TabBarModel::GoFirst(size_t index) {
    if (index >= tabs_.size() || !tabs_[index].CanGoBack()) return false;
    TabEntry& t = tabs_[index];
    t.history_index = 0;
    const auto& h = t.history[0];
    t.path     = h.path;
    t.title    = h.title;
    t.scroll_y = h.scroll_y;
    return true;
}

bool TabBarModel::GoLast(size_t index) {
    if (index >= tabs_.size() || !tabs_[index].CanGoForward()) return false;
    TabEntry& t = tabs_[index];
    t.history_index = static_cast<int32_t>(t.history.size()) - 1;
    const auto& h = t.history.back();
    t.path     = h.path;
    t.title    = h.title;
    t.scroll_y = h.scroll_y;
    return true;
}

bool TabBarModel::GoUpOneLevel(size_t index) {
    if (index >= tabs_.size()) return false;
    std::wstring parent = ExtractParentPath(tabs_[index].path);
    if (parent.empty() || PathsEqualCI(parent, tabs_[index].path)) return false;
    if (index == active_index_) {
        NavigateActive(parent);
        return true;
    }
    TabEntry& t = tabs_[index];
    if (t.locked) {
        OpenTab(parent, TabPos::Right, true, false, false);
        return true;
    }
    t.path  = parent;
    t.title = ExtractFolderName(parent);
    t.history.push_back(TabHistoryEntry{parent, t.title, 0});
    t.history_index = static_cast<int32_t>(t.history.size()) - 1;
    return true;
}

bool TabBarModel::ActivateTab(size_t index) {
    if (index >= tabs_.size()) return false;
    active_index_ = index;
    tabs_[index].last_active_seq = ++activation_clock_;
    return true;
}

bool TabBarModel::ActivateNext() {
    if (tabs_.size() <= 1) return false;
    return ActivateTab((active_index_ + 1) % tabs_.size());
}

bool TabBarModel::ActivatePrevious() {
    if (tabs_.size() <= 1) return false;
    return ActivateTab((active_index_ + tabs_.size() - 1) % tabs_.size());
}

bool TabBarModel::ActivateFirst() {
    return tabs_.empty() ? false : ActivateTab(0);
}

bool TabBarModel::ActivateLast() {
    return tabs_.empty() ? false : ActivateTab(tabs_.size() - 1);
}

bool TabBarModel::SwitchToLastActivated() {
    if (tabs_.size() <= 1) return false;
    size_t best = active_index_;
    uint64_t best_seq = 0;
    for (size_t i = 0; i < tabs_.size(); ++i) {
        if (i == active_index_) continue;
        if (tabs_[i].last_active_seq > best_seq) {
            best_seq = tabs_[i].last_active_seq;
            best = i;
        }
    }
    return (best != active_index_) ? ActivateTab(best) : false;
}

bool TabBarModel::CloseTab(size_t index, TabPos next_policy, bool force_locked) {
    if (index >= tabs_.size()) return false;
    if (tabs_[index].locked && !force_locked) return false;

    RecordClosedTab(tabs_[index]);
    tabs_.erase(tabs_.begin() + static_cast<ptrdiff_t>(index));

    if (tabs_.empty()) {
        active_index_ = 0;
    } else if (index == active_index_) {
        active_index_ = ComputeNextAfterClosed(index, next_policy);
        tabs_[active_index_].last_active_seq = ++activation_clock_;
    } else if (index < active_index_) {
        --active_index_;
    }
    return true;
}

size_t TabBarModel::CloseAllBut(size_t keep_index, bool force_locked) {
    if (keep_index >= tabs_.size()) return 0;
    uint64_t keep_id = tabs_[keep_index].id;
    size_t closed = 0;
    for (size_t i = tabs_.size(); i > 0; --i) {
        size_t idx = i - 1;
        if (tabs_[idx].id == keep_id) continue;
        if (tabs_[idx].locked && !force_locked) continue;
        RecordClosedTab(tabs_[idx]);
        tabs_.erase(tabs_.begin() + static_cast<ptrdiff_t>(idx));
        ++closed;
    }
    for (size_t i = 0; i < tabs_.size(); ++i) {
        if (tabs_[i].id == keep_id) {
            active_index_ = i;
            tabs_[i].last_active_seq = ++activation_clock_;
            break;
        }
    }
    return closed;
}

size_t TabBarModel::CloseLeft(size_t pivot_index, bool force_locked) {
    if (pivot_index >= tabs_.size() || pivot_index == 0) return 0;
    uint64_t active_id = tabs_[active_index_].id;
    size_t closed = 0;
    for (size_t i = pivot_index; i > 0; --i) {
        size_t idx = i - 1;
        if (tabs_[idx].locked && !force_locked) continue;
        RecordClosedTab(tabs_[idx]);
        tabs_.erase(tabs_.begin() + static_cast<ptrdiff_t>(idx));
        ++closed;
    }
    active_index_ = 0;
    for (size_t i = 0; i < tabs_.size(); ++i) {
        if (tabs_[i].id == active_id) { active_index_ = i; break; }
    }
    return closed;
}

size_t TabBarModel::CloseRight(size_t pivot_index, bool force_locked) {
    if (pivot_index + 1 >= tabs_.size()) return 0;
    uint64_t active_id = tabs_[active_index_].id;
    size_t closed = 0;
    for (size_t i = tabs_.size(); i > pivot_index + 1; --i) {
        size_t idx = i - 1;
        if (tabs_[idx].locked && !force_locked) continue;
        RecordClosedTab(tabs_[idx]);
        tabs_.erase(tabs_.begin() + static_cast<ptrdiff_t>(idx));
        ++closed;
    }
    active_index_ = std::min(active_index_, tabs_.size() - 1);
    for (size_t i = 0; i < tabs_.size(); ++i) {
        if (tabs_[i].id == active_id) { active_index_ = i; break; }
    }
    return closed;
}

bool TabBarModel::RestoreLastClosed(TabPos pos_policy) {
    if (closed_tabs_.empty()) return false;
    RecentEntry last = std::move(closed_tabs_.front());
    closed_tabs_.pop_front();
    OpenTab(last.path, pos_policy, true, false, false);
    return true;
}

size_t TabBarModel::CloneTab(size_t index, bool activate) {
    if (index >= tabs_.size()) return active_index_;
    TabEntry copy = tabs_[index];
    copy.id = next_id_++;
    copy.locked = false;
    size_t insert_idx = index + 1;
    tabs_.insert(tabs_.begin() + static_cast<ptrdiff_t>(insert_idx), std::move(copy));
    if (activate) {
        ActivateTab(insert_idx);
    } else if (insert_idx <= active_index_) {
        ++active_index_;
    }
    return insert_idx;
}

bool TabBarModel::ToggleLock(size_t index) {
    if (index >= tabs_.size()) return false;
    tabs_[index].locked = !tabs_[index].locked;
    return tabs_[index].locked;
}

void TabBarModel::SetAllLocked(bool locked) {
    for (auto& t : tabs_) t.locked = locked;
}

bool TabBarModel::SetAlias(size_t index, const std::wstring& alias) {
    if (index >= tabs_.size()) return false;
    tabs_[index].alias = TrimW(alias);
    return true;
}

bool TabBarModel::MoveTab(size_t from_index, size_t to_index) {
    if (from_index >= tabs_.size() || to_index >= tabs_.size() || from_index == to_index) {
        return false;
    }
    uint64_t active_id = tabs_[active_index_].id;
    TabEntry item = std::move(tabs_[from_index]);
    tabs_.erase(tabs_.begin() + static_cast<ptrdiff_t>(from_index));
    tabs_.insert(tabs_.begin() + static_cast<ptrdiff_t>(to_index), std::move(item));
    for (size_t i = 0; i < tabs_.size(); ++i) {
        if (tabs_[i].id == active_id) { active_index_ = i; break; }
    }
    return true;
}

void TabBarModel::SortByName() {
    if (tabs_.size() <= 1) return;
    uint64_t active_id = tabs_[active_index_].id;
    std::stable_sort(tabs_.begin(), tabs_.end(), [](const TabEntry& a, const TabEntry& b) {
        return ToLowerW(a.EffectiveTitle()) < ToLowerW(b.EffectiveTitle());
    });
    for (size_t i = 0; i < tabs_.size(); ++i) {
        if (tabs_[i].id == active_id) { active_index_ = i; break; }
    }
}

void TabBarModel::SortByPath() {
    if (tabs_.size() <= 1) return;
    uint64_t active_id = tabs_[active_index_].id;
    std::stable_sort(tabs_.begin(), tabs_.end(), [](const TabEntry& a, const TabEntry& b) {
        return ToLowerW(a.path) < ToLowerW(b.path);
    });
    for (size_t i = 0; i < tabs_.size(); ++i) {
        if (tabs_[i].id == active_id) { active_index_ = i; break; }
    }
}

void TabBarModel::SortByLastActivated() {
    if (tabs_.size() <= 1) return;
    uint64_t active_id = tabs_[active_index_].id;
    std::stable_sort(tabs_.begin(), tabs_.end(), [](const TabEntry& a, const TabEntry& b) {
        return a.last_active_seq > b.last_active_seq;
    });
    for (size_t i = 0; i < tabs_.size(); ++i) {
        if (tabs_[i].id == active_id) { active_index_ = i; break; }
    }
}

void TabBarModel::UpdateAmbiguousTitles(bool enabled, bool show_drive_letters) {
    std::map<std::wstring, int> counts;
    for (auto& t : tabs_) {
        t.display_title.clear();
        if (enabled && t.alias.empty()) {
            counts[ToLowerW(t.title)]++;
        }
    }
    for (auto& t : tabs_) {
        std::wstring base = t.title;
        if (enabled && t.alias.empty() && counts[ToLowerW(t.title)] > 1) {
            std::wstring parent = ExtractParentPath(t.path);
            std::wstring pname = ExtractFolderName(parent);
            if (!pname.empty() && pname != base) {
                base = base + L" (" + pname + L")";
            }
        }
        if (show_drive_letters && t.path.size() >= 2 && t.path[1] == L':') {
            base = std::wstring(1, t.path[0]) + L": " + base;
        }
        t.display_title = std::move(base);
    }
}

void TabBarModel::SetClosedHistoryCapacity(size_t cap) {
    closed_capacity_ = std::max<size_t>(1, cap);
    while (closed_tabs_.size() > closed_capacity_) closed_tabs_.pop_back();
}

void TabBarModel::SetRecentFilesCapacity(size_t cap) {
    recent_capacity_ = std::max<size_t>(1, cap);
    while (recent_files_.size() > recent_capacity_) recent_files_.pop_back();
}

void TabBarModel::RecordRecentFile(const std::wstring& path) {
    std::wstring norm = NormalizePath(path);
    if (norm.empty()) return;
    RecentEntry entry;
    entry.path      = norm;
    entry.title     = ExtractFolderName(norm);
    entry.timestamp = static_cast<uint64_t>(std::time(nullptr));
    recent_files_.erase(
        std::remove_if(recent_files_.begin(), recent_files_.end(),
                       [&](const RecentEntry& r) { return PathsEqualCI(r.path, norm); }),
        recent_files_.end());
    recent_files_.push_front(std::move(entry));
    while (recent_files_.size() > recent_capacity_) {
        recent_files_.pop_back();
    }
}

std::wstring TabBarModel::SerializeSession(bool locked_only) const {
    std::wstring out;
    for (const auto& t : tabs_) {
        if (locked_only && !t.locked) continue;
        if (!out.empty()) out.push_back(L';');
        if (t.locked) out += L"*";
        out += t.path;
    }
    return out;
}

size_t TabBarModel::RestoreSession(const std::wstring& serialized, bool activate_first) {
    size_t count = 0;
    size_t start = 0;
    while (start <= serialized.size()) {
        size_t semi = serialized.find(L';', start);
        std::wstring token = (semi == std::wstring::npos)
                                 ? serialized.substr(start)
                                 : serialized.substr(start, semi - start);
        token = TrimW(token);
        if (!token.empty()) {
            bool locked = false;
            if (token[0] == L'*') {
                locked = true;
                token.erase(0, 1);
            }
            if (!token.empty()) {
                OpenTab(token, TabPos::Rightmost, activate_first && count == 0, false, locked);
                ++count;
            }
        }
        if (semi == std::wstring::npos) break;
        start = semi + 1;
    }
    return count;
}

std::vector<size_t> TabBarModel::FilterTabs(const std::wstring& query) const {
    std::vector<size_t> matches;
    std::wstring q = ToLowerW(TrimW(query));
    for (size_t i = 0; i < tabs_.size(); ++i) {
        if (q.empty() ||
            ToLowerW(tabs_[i].EffectiveTitle()).find(q) != std::wstring::npos ||
            ToLowerW(tabs_[i].path).find(q) != std::wstring::npos) {
            matches.push_back(i);
        }
    }
    return matches;
}

const TabEntry* TabBarModel::ActiveTab() const {
    return (active_index_ < tabs_.size()) ? &tabs_[active_index_] : nullptr;
}

TabEntry* TabBarModel::ActiveTabMut() {
    return (active_index_ < tabs_.size()) ? &tabs_[active_index_] : nullptr;
}

const TabEntry* TabBarModel::TabAt(size_t index) const {
    return (index < tabs_.size()) ? &tabs_[index] : nullptr;
}

TabEntry* TabBarModel::TabAtMut(size_t index) {
    return (index < tabs_.size()) ? &tabs_[index] : nullptr;
}

} // namespace qt
