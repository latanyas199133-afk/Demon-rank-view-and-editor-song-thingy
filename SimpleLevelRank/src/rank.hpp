#pragma once
#include <algorithm>
#include <charconv>
#include <string_view>
#include <vector>

struct Level { int id; int stars; };
struct Page { std::vector<Level> levels; int total = -1; bool ok = false; };

inline int toInt(std::string_view s) {
    int v = -1;
    auto r = std::from_chars(s.data(), s.data() + s.size(), v);
    return r.ec == std::errc{} && r.ptr == s.data() + s.size() ? v : -1;
}
inline std::vector<std::string_view> splitBy(std::string_view s, char d) {
    std::vector<std::string_view> out;
    for (size_t at; (at = s.find(d)) != s.npos; s.remove_prefix(at + 1)) out.push_back(s.substr(0, at));
    out.push_back(s);
    return out;
}
// Server reply: levels#creators#songs#total:offset:pageSize#hash
inline Page parsePage(std::string_view body) {
    Page page;
    auto parts = splitBy(body, '#');
    if (parts.size() < 4) return page;
    for (auto object : splitBy(parts[0], '|')) {
        auto f = splitBy(object, ':');
        Level level{0, 0};
        for (size_t i = 0; i + 1 < f.size(); i += 2) {
            if (f[i] == "1") level.id = toInt(f[i + 1]);
            else if (f[i] == "18") level.stars = toInt(f[i + 1]);
        }
        if (level.id <= 0) return page;
        page.levels.push_back(level);
    }
    page.total = toInt(splitBy(parts[3], ':')[0]);
    page.ok = page.total >= 0;
    return page;
}
// More stars first, then older ID first.
inline void sortGroup(std::vector<Level>& v) {
    std::sort(v.begin(), v.end(), [](Level a, Level b) { return a.stars != b.stars ? a.stars > b.stars : a.id < b.id; });
    v.erase(std::unique(v.begin(), v.end(), [](Level a, Level b) { return a.id == b.id; }), v.end());
}

constexpr int kGroupCount = 9, kLengths = 6, kSlots = kGroupCount * kLengths;
struct Slot { int page = 0, total = -1; bool done = false, capped = false; };

// Which scanned group a level belongs to (-1: extreme, auto or unrated)
inline int groupOf(int stars, int demonDifficulty) {
    if (stars == 10) switch (demonDifficulty) {
        case 5: return 0; case 4: return 2; case 3: return 3; case 6: return -1; default: return 1;
    }
    if (stars >= 8 && stars <= 9) return 4;
    if (stars >= 6) return stars <= 7 ? 5 : -1;
    if (stars >= 4) return 6;
    return stars == 3 ? 7 : stars == 2 ? 8 : -1;
}
// Page 0 of everything first (gives the counts), then the viewed difficulty, then the rest
inline int pickSlot(Slot const (&slots)[kSlots], int priority) {
    for (int i = 0; i < kSlots; ++i) if (!slots[i].done && slots[i].total < 0) return i;
    if (priority >= 0) for (int i = priority * kLengths; i < (priority + 1) * kLengths; ++i) if (!slots[i].done) return i;
    for (int i = 0; i < kSlots; ++i) if (!slots[i].done) return i;
    return -1;
}
