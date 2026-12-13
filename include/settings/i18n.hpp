#pragma once
/// @file i18n.hpp
/// @brief Live localization & RTL directionality bridge for VAXP Settings App,
///        backed by `nisaba::i18n` (.po / .mo / .lang) and `nisaba::backend_os::LocaleWatcher`.

#include "nisaba/i18n/i18n.hpp"
#include "nisaba/backend_os/locale_watcher.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace settings::i18n {

inline constexpr std::string_view kDomain = "vaxp_settings";

using TextMeasurerFn = float(*)(void* user_data, std::string_view text, float font_sz);

namespace detail {

struct TransparentStringHash {
    using is_transparent = void;
    size_t operator()(std::string_view sv) const noexcept {
        return std::hash<std::string_view>{}(sv);
    }
};

using WidthBucketMap = std::unordered_map<std::string, float, TransparentStringHash, std::equal_to<>>;

struct TextWidthCache {
    std::unordered_map<int32_t, WidthBucketMap> buckets;
    size_t entry_count{0};

    void clear() noexcept {
        buckets.clear();
        entry_count = 0;
    }
};

struct TextMeasurerState {
    TextMeasurerFn fn{nullptr};
    void* user_data{nullptr};
    TextWidthCache cache;
};

inline TextMeasurerState& text_measurer_state() noexcept {
    static TextMeasurerState s_state;
    return s_state;
}

inline nisaba::backend_os::LocaleWatcher& watcher() noexcept {
    static nisaba::backend_os::LocaleWatcher s_watcher;
    return s_watcher;
}

inline nisaba::i18n::LocaleSource map_source(nisaba::backend_os::OsLocaleSource s) noexcept {
    using S = nisaba::backend_os::OsLocaleSource;
    using D = nisaba::i18n::LocaleSource;
    switch (s) {
        case S::ObsidianSocket:  return D::ObsidianSocket;
        case S::ObsidianConfig:  return D::ObsidianConfig;
        case S::SystemdLocale:   return D::SystemdLocale;
        case S::PosixEnv:        return D::PosixEnv;
        case S::WindowsRegistry: return D::WindowsRegistry;
        case S::WebNavigator:    return D::WebNavigator;
        case S::AndroidConfig:   return D::AndroidConfig;
        case S::Default:         break;
    }
    return D::Default;
}

} // namespace detail

/// Initializes catalogs (.mo/.po/.lang) and starts live event-driven OS locale watching.
inline void initialize() {
    auto& eng = nisaba::i18n::global();
    eng.set_default_domain(std::string(kDomain));
    eng.set_fallback_locale(nisaba::i18n::Locale("en", "US"));

    eng.bind_text_domain(kDomain, "/usr/share/vaxp_settings/locales");
    eng.load_directory("/usr/local/share/vaxp_settings/locales", kDomain);
    eng.load_directory("locales", kDomain);
    eng.load_directory("../locales", kDomain);

    auto& w = detail::watcher();
    w.on_locale_changed.connect([](const nisaba::backend_os::DetectedLocale& det) {
        auto& e = nisaba::i18n::global();
        e.set_mode(nisaba::i18n::LocaleMode::System);
        e.notify_system_locale(det.tag, detail::map_source(det.source));
        e.poll_pending_updates();
    });

    auto initial = w.start();
    eng.set_mode(nisaba::i18n::LocaleMode::System);
    eng.notify_system_locale(initial.tag, detail::map_source(initial.source));
    eng.poll_pending_updates();
}

/// Cleanly stops background OS locale watcher thread before exit.
inline void shutdown() {
    detail::watcher().stop();
}

/// Must be called from the UI update loop; returns true when live locale changed.
inline bool poll() {
    bool changed = detail::watcher().poll_pending();
    if (nisaba::i18n::global().poll_pending_updates()) {
        changed = true;
    }
    if (changed) {
        detail::text_measurer_state().cache.clear();
    }
    return changed;
}

/// Immediately applies a chosen locale (e.g. from Date & Region page) on the UI thread.
inline void set_locale_live(std::string_view tag) {
    auto& eng = nisaba::i18n::global();
    eng.set_mode(nisaba::i18n::LocaleMode::System);
    eng.notify_system_locale(tag, nisaba::i18n::LocaleSource::ObsidianSocket);
    eng.poll_pending_updates();
    detail::text_measurer_state().cache.clear();
}

/// Binds an exact font-shaping text width measurer (e.g. `nisaba::gpu::Context::textBounds`).
inline void set_text_measurer(TextMeasurerFn fn, void* user_data) noexcept {
    auto& st = detail::text_measurer_state();
    if (st.fn != fn || st.user_data != user_data) {
        st.fn = fn;
        st.user_data = user_data;
        st.cache.clear();
    }
}

inline void clear_text_width_cache() noexcept {
    detail::text_measurer_state().cache.clear();
}

[[nodiscard]] inline bool is_rtl() {
    return nisaba::i18n::global().is_rtl();
}

namespace detail {

[[nodiscard]] inline bool is_rtl_codepoint(uint32_t cp) noexcept {
    return (cp >= 0x0590u && cp <= 0x08FFu) ||
           (cp >= 0xFB1Du && cp <= 0xFDFFu) ||
           (cp >= 0xFE70u && cp <= 0xFEFFu);
}

[[nodiscard]] inline bool contains_rtl_script(std::string_view s) noexcept {
    for (size_t i = 0; i < s.size(); ) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80u) {
            ++i;
        } else if ((c & 0xE0u) == 0xC0u) {
            const uint32_t cp = ((c & 0x1Fu) << 6) |
                                ((i + 1 < s.size()) ? (static_cast<unsigned char>(s[i + 1]) & 0x3Fu) : 0u);
            if (is_rtl_codepoint(cp)) return true;
            i += 2;
        } else if ((c & 0xF0u) == 0xE0u) {
            const uint32_t cp = ((c & 0x0Fu) << 12) |
                                ((i + 1 < s.size()) ? ((static_cast<unsigned char>(s[i + 1]) & 0x3Fu) << 6) : 0u) |
                                ((i + 2 < s.size()) ? (static_cast<unsigned char>(s[i + 2]) & 0x3Fu) : 0u);
            if (is_rtl_codepoint(cp)) return true;
            i += 3;
        } else {
            i += 4;
        }
    }
    return false;
}

[[nodiscard]] inline bool starts_with_ltr_strong(std::string_view s) noexcept {
    for (size_t i = 0; i < s.size(); ) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80u) {
            if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) return true;
            ++i;
        } else if ((c & 0xE0u) == 0xC0u) {
            const uint32_t cp = ((c & 0x1Fu) << 6) |
                                ((i + 1 < s.size()) ? (static_cast<unsigned char>(s[i + 1]) & 0x3Fu) : 0u);
            if (is_rtl_codepoint(cp)) return false;
            i += 2;
        } else if ((c & 0xF0u) == 0xE0u) {
            const uint32_t cp = ((c & 0x0Fu) << 12) |
                                ((i + 1 < s.size()) ? ((static_cast<unsigned char>(s[i + 1]) & 0x3Fu) << 6) : 0u) |
                                ((i + 2 < s.size()) ? (static_cast<unsigned char>(s[i + 2]) & 0x3Fu) : 0u);
            if (cp == 0x200Eu) return true;
            if (cp == 0x200Fu || is_rtl_codepoint(cp)) return false;
            i += 3;
        } else {
            i += 4;
        }
    }
    return false;
}

/// Ensures parentheses inside RTL strings resolve both brackets to matching directions
/// under `nisaba::text::Bidi` (which lacks UAX #9 N0 bracket-pair resolution and treats
/// U+2069 PDI as strong LTR).
[[nodiscard]] inline std::string normalize_rtl_bidi(std::string s) {
    if (!nisaba::i18n::global().is_rtl() || s.empty() || !contains_rtl_script(s)) {
        return s;
    }
    const bool needs_leading_rlm = starts_with_ltr_strong(s);
    const bool has_paren = (s.find('(') != std::string::npos);
    if (!needs_leading_rlm && !has_paren) {
        return s;
    }

    std::string out;
    out.reserve(s.size() + 20);
    if (needs_leading_rlm) {
        out += "\xE2\x80\x8F";
    }

    size_t i = 0;
    while (i < s.size()) {
        if (s[i] == '(') {
            const size_t close = s.find(')', i + 1);
            if (close != std::string::npos) {
                const std::string_view inner(s.data() + i + 1, close - i - 1);
                if (inner.find('(') == std::string_view::npos && inner.find('\n') == std::string_view::npos) {
                    if (contains_rtl_script(inner)) {
                        out += "\xE2\x80\x8F(\xE2\x80\x8F";
                        out.append(inner);
                        out += "\xE2\x80\x8F)\xE2\x80\x8F";
                    } else {
                        out += "\xE2\x80\x8E(";
                        out.append(inner);
                        out += ")\xE2\x80\x8E";
                    }
                    i = close + 1;
                    continue;
                }
            }
        }
        out.push_back(s[i]);
        ++i;
    }
    return out;
}

} // namespace detail

[[nodiscard]] inline std::string tr(std::string_view key,
                                    const nisaba::i18n::NamedArgs& args = {}) {
    return detail::normalize_rtl_bidi(nisaba::i18n::global().translate(key, args, kDomain));
}

[[nodiscard]] inline std::string tr_fmt(std::string_view key,
                                        const nisaba::i18n::PositionalArgs& args) {
    return detail::normalize_rtl_bidi(nisaba::i18n::global().translate_positional(key, args, kDomain));
}

[[nodiscard]] inline std::string tr_plural(std::string_view key,
                                           int64_t count,
                                           const nisaba::i18n::NamedArgs& args = {}) {
    return detail::normalize_rtl_bidi(nisaba::i18n::global().translate_plural(key, count, args, kDomain));
}

[[nodiscard]] inline std::string weekday_full(int wday) {
    static constexpr const char* kKeys[7] = {
        "time.day_sun", "time.day_mon", "time.day_tue", "time.day_wed",
        "time.day_thu", "time.day_fri", "time.day_sat"
    };
    return tr(kKeys[std::clamp(wday, 0, 6)]);
}

[[nodiscard]] inline std::string month_full(int mon) {
    static constexpr const char* kKeys[12] = {
        "time.mon_jan", "time.mon_feb", "time.mon_mar", "time.mon_apr",
        "time.mon_may", "time.mon_jun", "time.mon_jul", "time.mon_aug",
        "time.mon_sep", "time.mon_oct", "time.mon_nov", "time.mon_dec"
    };
    return tr(kKeys[std::clamp(mon, 0, 11)]);
}

[[nodiscard]] inline std::string ampm(bool is_pm) {
    return tr(is_pm ? "time.pm" : "time.am");
}

/// Exact UTF-8 visual text width using the bound GPU font-shaping measurer when available
/// (cached per font size so RTL right-alignment, centering, and carets stay pixel-accurate),
/// falling back to codepoint width estimation before a canvas context is bound.
[[nodiscard]] inline float utf8_text_width(std::string_view text, float font_sz) noexcept {
    if (text.empty() || font_sz <= 0.0f) return 0.0f;

    auto& st = detail::text_measurer_state();
    if (st.fn != nullptr) {
        const int32_t sz_key = static_cast<int32_t>(std::lround(font_sz * 100.0f));
        auto& bucket = st.cache.buckets[sz_key];
        if (auto it = bucket.find(text); it != bucket.end()) {
            return it->second;
        }
        const float measured = std::max(0.0f, st.fn(st.user_data, text, font_sz));
        if (st.cache.entry_count >= 2048) {
            st.cache.clear();
        }
        st.cache.buckets[sz_key].emplace(std::string(text), measured);
        ++st.cache.entry_count;
        return measured;
    }

    float units = 0.0f;
    for (size_t i = 0; i < text.size(); ) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c < 0x80u) {
            if (c == ' ' || c == 'i' || c == 'l' || c == 'I' || c == '.' || c == ',' || c == ':') {
                units += 0.30f;
            } else if (c == 'm' || c == 'w' || c == 'M' || c == 'W') {
                units += 0.72f;
            } else {
                units += 0.52f;
            }
            ++i;
        } else if ((c & 0xE0u) == 0xC0u) {
            // 2-byte UTF-8 (Arabic / Hebrew / Cyrillic / Latin-Ext)
            uint32_t cp = ((c & 0x1Fu) << 6) | ((i + 1 < text.size()) ? (static_cast<unsigned char>(text[i + 1]) & 0x3Fu) : 0u);
            if (cp >= 0x064Bu && cp <= 0x065Fu) {
                units += 0.0f; // Arabic combining diacritic mark
            } else if (cp >= 0x0600u && cp <= 0x06FFu) {
                units += 0.44f; // Connected Arabic letter average advance
            } else {
                units += 0.52f;
            }
            i += 2;
        } else if ((c & 0xF0u) == 0xE0u) {
            // 3-byte UTF-8 (CJK / punctuation / BiDi controls)
            uint32_t cp = ((c & 0x0Fu) << 12) |
                          ((i + 1 < text.size()) ? ((static_cast<unsigned char>(text[i + 1]) & 0x3Fu) << 6) : 0u) |
                          ((i + 2 < text.size()) ? (static_cast<unsigned char>(text[i + 2]) & 0x3Fu) : 0u);
            if (cp == 0x061Cu || cp == 0x200Eu || cp == 0x200Fu || (cp >= 0x2066u && cp <= 0x2069u)) {
                units += 0.0f; // Unicode BiDi directional marks/isolates (zero width)
            } else {
                units += 0.75f;
            }
            i += 3;
        } else {
            units += 0.85f;
            i += 4;
        }
    }
    return units * font_sz;
}

} // namespace settings::i18n

