#include "settings/views/keyboard_view.hpp"
#include "settings/i18n.hpp"
#include "settings/vaxp_ui.hpp"
#include "settings/vector_icons.hpp"
#include "nisaba/canvas/paint.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>

namespace settings {

namespace {

struct LayoutPreset {
    const char* code;
    const char* key;
    const char* badge;
};

constexpr LayoutPreset kLayoutPresets[] = {
    {"us",  "keyboard.lang_en_us", "US"},
    {"ara", "keyboard.lang_ar",    "AR"},
    {"gb",  "keyboard.lang_en_gb", "UK"},
    {"fr",  "keyboard.lang_fr",    "FR"},
    {"de",  "keyboard.lang_de",    "DE"},
    {"es",  "keyboard.lang_es",    "ES"},
    {"ru",  "keyboard.lang_ru",    "RU"},
    {"tr",  "keyboard.lang_tr",    "TR"},
    {"fa",  "keyboard.lang_fa",    "FA"},
};

struct ShortcutPreset {
    const char* opt;
    const char* label;
};

constexpr ShortcutPreset kShortcutPresets[] = {
    {"grp:win_space_toggle",  "Super + Space"},
    {"grp:alt_shift_toggle",  "Alt + Shift"},
    {"grp:ctrl_shift_toggle", "Ctrl + Shift"},
    {"grp:caps_toggle",       "Caps Lock"},
};

std::vector<std::string> split_csv(const std::string& s) {
    std::vector<std::string> out;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, ',')) {
        size_t a = item.find_first_not_of(" \t");
        if (a == std::string::npos) continue;
        size_t b = item.find_last_not_of(" \t");
        out.push_back(item.substr(a, b - a + 1));
    }
    if (out.empty()) out.push_back("us");
    return out;
}

std::string join_csv(const std::vector<std::string>& items) {
    std::string res;
    for (size_t i = 0; i < items.size(); ++i) {
        if (i > 0) res += ",";
        res += items[i];
    }
    return res.empty() ? "us" : res;
}

} // namespace

KeyboardView::KeyboardView(std::function<void(SectionId)> navigate_cb)
    : navigate_cb_(std::move(navigate_cb)) {
    sync_from_config();
}

void KeyboardView::sync_from_config() {
    cfg_ = services::AsgardConfigService::instance().get().keyboard;
    active_layouts_ = split_csv(cfg_.layout);
    if (dragging_slider_ != 0) {
        sliders_[0] = std::clamp((static_cast<float>(cfg_.repeat_rate) - 5.0f) / 55.0f, 0.0f, 1.0f);
    }
    if (dragging_slider_ != 1) {
        sliders_[1] = std::clamp((static_cast<float>(cfg_.repeat_delay) - 150.0f) / 850.0f, 0.0f, 1.0f);
    }
}

void KeyboardView::update(float /*dt*/) {
    sync_from_config();
}

std::string KeyboardView::get_status_badge() const {
    std::string out;
    for (size_t i = 0; i < active_layouts_.size() && i < 2; ++i) {
        if (i > 0) out += " / ";
        std::string up = active_layouts_[i];
        if (up == "ara") up = "AR";
        else {
            for (char& c : up) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
        out += up;
    }
    if (active_layouts_.size() > 2) out += "+";
    return out.empty() ? "US" : out;
}

void KeyboardView::toggle_layout(const std::string& code) {
    auto it = std::find(active_layouts_.begin(), active_layouts_.end(), code);
    if (it != active_layouts_.end()) {
        if (active_layouts_.size() <= 1) return;
        active_layouts_.erase(it);
    } else {
        active_layouts_.push_back(code);
    }
    cfg_.layout = join_csv(active_layouts_);
    services::AsgardConfigService::instance().set_key("keyboard", "layout", cfg_.layout);
}

void KeyboardView::commit_slider(int idx, bool force) {
    auto now = std::chrono::steady_clock::now();
    if (!force && (now - last_commit_) < std::chrono::milliseconds(90)) return;
    last_commit_ = now;

    auto& svc = services::AsgardConfigService::instance();
    if (idx == 0) {
        int rate = static_cast<int>(std::lround(5.0f + std::clamp(sliders_[0], 0.0f, 1.0f) * 55.0f));
        cfg_.repeat_rate = rate;
        svc.set_int("keyboard", "repeat_rate", rate);
    } else if (idx == 1) {
        int delay = static_cast<int>(std::lround((150.0f + std::clamp(sliders_[1], 0.0f, 1.0f) * 850.0f) / 10.0f)) * 10;
        cfg_.repeat_delay = delay;
        svc.set_int("keyboard", "repeat_delay", delay);
    }
}

void KeyboardView::render(nisaba::gpu::GpuCanvas& canvas, const nisaba::Rect& content_rect, const Palette& pal, const UnitScale& scale) {
    last_content_rect_ = content_rect;
    rects_layouts_.clear();
    rects_shortcuts_.clear();
    rects_models_.clear();
    rects_variants_.clear();

    const float u = scale.u;
    const bool rtl = i18n::is_rtl();
    auto col = vaxp::compute_column(content_rect, u);
    const float cx = col.x;
    const float avail_w = col.w;
    const float start_y = content_rect.top() + 12.0f * u;
    float cy = start_y - scroll_y_;

    const float ix = cx + 16.0f * u;
    const float iw = avail_w - 32.0f * u;
    const float row_h = 44.0f * u;
    const float sl_row_h = 48.0f * u;

    // 0. Direct link to Shortcuts page
    if (navigate_cb_) {
        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, row_h), pal, u);
        rect_nav_shortcuts_ = vaxp::draw_navigation_row(
            canvas, cx, avail_w, cy, row_h, i18n::tr("keyboard.shortcuts_nav_title"), i18n::tr("keyboard.shortcuts_nav_sub"),
            false, mouse_x_, mouse_y_, pal, u, false);
        cy += row_h + 18.0f * u;
    } else {
        rect_nav_shortcuts_ = {};
    }

    // 1. Key Repeat Rate & Delay
    cy += vaxp::draw_section_header(canvas, cx, cy, i18n::tr("keyboard.sec_repeat"), pal, u, avail_w);
    {
        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, sl_row_h * 2.0f), pal, u);

        int rate = static_cast<int>(std::lround(5.0f + sliders_[0] * 55.0f));
        char rbuf[32];
        std::snprintf(rbuf, sizeof(rbuf), "%d /s", rate);
        rect_sliders_[0] = vaxp::draw_inline_slider_row(canvas, cx, avail_w, cy, sl_row_h, i18n::tr("keyboard.repeat_rate"), rbuf, sliders_[0], pal, u, true);

        int delay = static_cast<int>(std::lround((150.0f + sliders_[1] * 850.0f) / 10.0f)) * 10;
        char dbuf[32];
        std::snprintf(dbuf, sizeof(dbuf), "%d ms", delay);
        rect_sliders_[1] = vaxp::draw_inline_slider_row(canvas, cx, avail_w, cy + sl_row_h, sl_row_h, i18n::tr("keyboard.repeat_delay"), dbuf, sliders_[1], pal, u, false);

        cy += sl_row_h * 2.0f + 24.0f * u;
    }

    // 2. Switch Input Source Shortcut
    cy += vaxp::draw_section_header(canvas, cx, cy, i18n::tr("keyboard.input_shortcut"), pal, u, avail_w);
    {
        const float card_h = 54.0f * u;
        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, card_h), pal, u);

        float tray_h = 30.0f * u;
        float tray_y = cy + (card_h - tray_h) * 0.5f;
        std::vector<std::string> klabels;
        int sel_k = -1;
        for (int i = 0; i < 4; ++i) {
            klabels.emplace_back(kShortcutPresets[i].label);
            if (cfg_.options.find(kShortcutPresets[i].opt) != std::string::npos) sel_k = i;
        }
        auto krects = vaxp::draw_segmented_control(
            canvas, *nisaba::Rect::from_xywh(ix, tray_y, iw, tray_h),
            klabels, sel_k, mouse_x_, mouse_y_, pal, u, "seg:keyboard:shortcut");
        for (int i = 0; i < 4 && i < static_cast<int>(krects.size()); ++i) {
            rects_shortcuts_.push_back({krects[i], kShortcutPresets[i].opt});
        }
        cy += card_h + 24.0f * u;
    }

    // 3. Input Sources (3x3 VAXP Rounded Tile Grid)
    cy += vaxp::draw_section_header(canvas, cx, cy, i18n::tr_fmt("keyboard.input_sources", {cfg_.layout}), pal, u, avail_w);
    {
        constexpr int cols = 3;
        float gap_x = 10.0f * u, gap_y = 10.0f * u;
        float cell_w = (iw - gap_x * (cols - 1)) / cols;
        float cell_h = 44.0f * u;
        float card_h = 28.0f * u + 3.0f * cell_h + 2.0f * gap_y;
        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, card_h), pal, u);

        float iy = cy + 14.0f * u;
        for (size_t i = 0; i < std::size(kLayoutPresets); ++i) {
            int row = static_cast<int>(i) / cols;
            int col_i = static_cast<int>(i) % cols;
            float cell_x = rtl
                ? (cx + avail_w - 16.0f * u - cell_w - col_i * (cell_w + gap_x))
                : (ix + col_i * (cell_w + gap_x));
            auto r = *nisaba::Rect::from_xywh(cell_x, iy + row * (cell_h + gap_y), cell_w, cell_h);

            auto it = std::find(active_layouts_.begin(), active_layouts_.end(), kLayoutPresets[i].code);
            bool sel = (it != active_layouts_.end());
            bool hov = rect_contains(r, mouse_x_, mouse_y_);

            nisaba::Color bg = sel ? pal.mint : vaxp::button_fill(pal, hov);
            canvas.fill_round_rect(r, 10.0f * u, 10.0f * u, nisaba::Paint(bg));

            const std::string lang_name = i18n::tr(kLayoutPresets[i].key);
            std::string sub_lbl = sel
                ? ("#" + std::to_string(std::distance(active_layouts_.begin(), it) + 1) + " (" + kLayoutPresets[i].code + ")")
                : std::string(kLayoutPresets[i].code);
            nisaba::Color scol = sel ? nisaba::Color::from_rgba8(255, 255, 255, 215) : pal.faint;

            if (rtl) {
                float nw = i18n::utf8_text_width(lang_name, 12.2f * u);
                float sw = i18n::utf8_text_width(sub_lbl, 10.2f * u);
                canvas.draw_text(r.right() - 12.0f * u - nw, r.top() + 19.0f * u, lang_name,
                                 nisaba::Paint(sel ? pal.on_mint : pal.ink), 12.2f * u, "sans");
                canvas.draw_text(r.right() - 12.0f * u - sw, r.top() + 34.5f * u, sub_lbl,
                                 nisaba::Paint(scol), 10.2f * u, "sans");
            } else {
                canvas.draw_text(r.left() + 12.0f * u, r.top() + 19.0f * u, lang_name,
                                 nisaba::Paint(sel ? pal.on_mint : pal.ink), 12.2f * u, "sans");
                canvas.draw_text(r.left() + 12.0f * u, r.top() + 34.5f * u, sub_lbl,
                                 nisaba::Paint(scol), 10.2f * u, "sans");
            }

            rects_layouts_.push_back({r, kLayoutPresets[i].code});
        }
        cy += card_h + 24.0f * u;
    }

    // 4. XKB Model & Variant (`keyboard.model`, `keyboard.variant`)
    cy += vaxp::draw_section_header(canvas, cx, cy, i18n::tr("keyboard.sec_xkb"), pal, u, avail_w);
    {
        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, row_h * 2.0f), pal, u);
        auto draw_seg = [&](float ry, const std::string& title, const char* anim_key,
                            const std::vector<std::pair<const char*, std::string>>& opts,
                            const std::string& cur, std::vector<PillHit>& out, bool divider) {
            if (rtl) {
                float lw = i18n::utf8_text_width(title, 13.0f * u);
                canvas.draw_text(cx + avail_w - 16.0f * u - lw, ry + row_h * 0.5f + 4.5f * u, title, nisaba::Paint(pal.ink), 13.0f * u, "sans");
            } else {
                canvas.draw_text(ix, ry + row_h * 0.5f + 4.5f * u, title, nisaba::Paint(pal.ink), 13.0f * u, "sans");
            }
            float tw = 276.0f * u, th = 30.0f * u;
            float tx = rtl ? (cx + 16.0f * u) : (cx + avail_w - 16.0f * u - tw);
            std::vector<std::string> lbs;
            int sel = 0;
            for (size_t i = 0; i < opts.size(); ++i) {
                lbs.push_back(opts[i].second);
                if (cur == opts[i].first) sel = static_cast<int>(i);
            }
            auto rs = vaxp::draw_segmented_control(
                canvas, *nisaba::Rect::from_xywh(tx, ry + (row_h - th) * 0.5f, tw, th),
                lbs, sel, mouse_x_, mouse_y_, pal, u, anim_key);
            for (size_t i = 0; i < rs.size() && i < opts.size(); ++i) out.push_back({rs[i], opts[i].first});
            if (divider) vaxp::draw_row_divider(canvas, cx, avail_w, ry + row_h, pal, u);
        };
        draw_seg(cy, i18n::tr("keyboard.kbd_model"), "seg:kbd:model",
                 {{"pc105", "PC 105"}, {"pc104", "PC 104"}, {"pc101", "PC 101"}, {"", i18n::tr("common.auto")}},
                 cfg_.model, rects_models_, true);
        draw_seg(cy + row_h, i18n::tr("keyboard.layout_variant"), "seg:kbd:variant",
                 {{"", i18n::tr("common.default")}, {"intl", "Intl"}, {"dvorak", "Dvorak"}, {"colemak", "Colemak"}},
                 cfg_.variant, rects_variants_, false);
        cy += row_h * 2.0f + 24.0f * u;
    }

    float total_h = (cy + scroll_y_) - start_y;
    float visible_h = content_rect.height() - 16.0f * u;
    max_scroll_ = std::max(0.0f, total_h - visible_h);
    scroll_y_ = std::clamp(scroll_y_, 0.0f, max_scroll_);
    vaxp::draw_scrollbar(canvas, content_rect, scroll_y_, max_scroll_, total_h, pal, u);
}

bool KeyboardView::handle_pointer_down(float x, float y) {
    mouse_x_ = x;
    mouse_y_ = y;

    if (navigate_cb_ && rect_nav_shortcuts_.width() > 0.0f && rect_contains(rect_nav_shortcuts_, x, y)) {
        navigate_cb_(SectionId::Shortcuts);
        return true;
    }

    for (const auto& p : rects_layouts_) {
        if (rect_contains(p.rect, x, y)) {
            toggle_layout(p.value);
            return true;
        }
    }
    for (const auto& p : rects_shortcuts_) {
        if (rect_contains(p.rect, x, y)) {
            cfg_.options = p.value;
            services::AsgardConfigService::instance().set_key("keyboard", "options", p.value);
            return true;
        }
    }
    for (const auto& p : rects_models_) {
        if (rect_contains(p.rect, x, y)) {
            cfg_.model = p.value;
            services::AsgardConfigService::instance().set_key("keyboard", "model", p.value);
            return true;
        }
    }
    for (const auto& p : rects_variants_) {
        if (rect_contains(p.rect, x, y)) {
            cfg_.variant = p.value;
            services::AsgardConfigService::instance().set_key("keyboard", "variant", p.value);
            return true;
        }
    }
    for (int i = 0; i < 2; ++i) {
        if (rect_contains(rect_sliders_[i], x, y)) {
            dragging_slider_ = i;
            float w = std::max(1.0f, rect_sliders_[i].width());
            sliders_[i] = std::clamp((x - rect_sliders_[i].left()) / w, 0.0f, 1.0f);
            commit_slider(i, true);
            return true;
        }
    }
    return false;
}

void KeyboardView::handle_pointer_move(float x, float y) {
    mouse_x_ = x;
    mouse_y_ = y;
    if (dragging_slider_ >= 0 && dragging_slider_ < 2) {
        float w = std::max(1.0f, rect_sliders_[dragging_slider_].width());
        sliders_[dragging_slider_] = std::clamp((x - rect_sliders_[dragging_slider_].left()) / w, 0.0f, 1.0f);
        commit_slider(dragging_slider_, false);
    }
}

void KeyboardView::handle_pointer_up(float x, float y) {
    mouse_x_ = x;
    mouse_y_ = y;
    if (dragging_slider_ >= 0) {
        commit_slider(dragging_slider_, true);
        dragging_slider_ = -1;
    }
}

bool KeyboardView::handle_scroll(float x, float y, float dy) {
    if (last_content_rect_.width() > 0.0f && !rect_contains(last_content_rect_, x, y)) return false;
    if (max_scroll_ <= 0.0f) return false;
    float step = (std::abs(dy) > 10.0f) ? (dy * 2.5f) : (dy * 36.0f);
    scroll_y_ = std::clamp(scroll_y_ - step, 0.0f, max_scroll_);
    return true;
}

} // namespace settings
