#pragma once
/// @file vaxp_ui.hpp
/// @brief VAXP Settings UI Design Kit (Native VAXP-OS Settings UI Design Kit).
/// Provides crisp 12px-radius cards, 16px-inset hairline dividers, VAXP 38x20 switches,
/// 20px-handle sliders, pill segmented controls, gradient RowIcon tiles, Appearance preview
/// cards, AccentSwatch circles with concentric rings, and slim overlay scrollbars.
/// Respects Palette::dark(), Palette::light(), and Palette::live(seed).

#include "nisaba/gpu/gpu_canvas.hpp"
#include "nisaba/canvas/paint.hpp"
#include "nisaba/path/path_builder.hpp"
#include "nisaba/shaders/shader.hpp"
#include "nisaba/effects/drop_shadow.hpp"
#include "nisaba/math/rect.hpp"
#include "nisaba/animation/spring_controller.hpp"
#include "settings/theme.hpp"
#include "settings/i18n.hpp"
#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace settings::vaxp {

// -----------------------------------------------------------------------------
// Nisaba SpringController Physics Pool (VAXP Fluid Control Animations)
// -----------------------------------------------------------------------------

/// Exact VAXP SegmentedControl spring: critically damped, kGlideResponse = 0.30s.
inline nisaba::animation::SpringDescription vaxp_glide_spring() noexcept {
    constexpr float omega = 2.0f * std::numbers::pi_v<float> / 0.30f;
    return nisaba::animation::SpringDescription::from_ratio_and_frequency(1.0f, omega, 1.0f);
}

/// Crisp zero-overshoot spring for VAXP Switches & Sidebar Pill (~210ms settle).
inline nisaba::animation::SpringDescription vaxp_switch_spring() noexcept {
    return nisaba::animation::SpringDescription::from_ratio_and_frequency(1.0f, 25.0f, 1.0f);
}

inline nisaba::Color mix_color(nisaba::Color a, nisaba::Color b, float t) noexcept {
    t = std::clamp(t, 0.0f, 1.0f);
    auto au = a.to_color_u8();
    auto bu = b.to_color_u8();
    auto ch = [t](uint8_t x, uint8_t y) -> uint8_t {
        return static_cast<uint8_t>(std::lround(static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * t));
    };
    return nisaba::Color::from_rgba8(ch(au.r, bu.r), ch(au.g, bu.g), ch(au.b, bu.b), ch(au.a, bu.a));
}

/// Manages keyed `nisaba::animation::SpringController` instances driven by `SchedulerBinding`.
/// First observation snaps immediately (no unwanted slide on initial page load); subsequent
/// target changes animate with full momentum preservation and zero idle CPU after settling.
class SpringPool {
public:
    static SpringPool& instance() {
        static SpringPool pool;
        return pool;
    }

    nisaba::animation::SpringController& sample(std::string_view key, float target,
                                                const nisaba::animation::SpringDescription& desc,
                                                bool snap_now = false) {
        std::string k(key);
        auto it = controllers_.find(k);
        if (it == controllers_.end()) {
            auto ctrl = std::make_unique<nisaba::animation::SpringController>(desc, target);
            ctrl->set_tolerance(1e-3f, 1e-2f);
            ctrl->snap_to(target);
            auto& ref = *ctrl;
            controllers_.emplace(std::move(k), std::move(ctrl));
            return ref;
        }
        auto& ctrl = *it->second;
        if (snap_now) {
            ctrl.snap_to(target);
        } else if (std::abs(ctrl.target() - target) > 1e-4f) {
            ctrl.animate_to(target);
        }
        return ctrl;
    }

private:
    SpringPool() = default;
    std::unordered_map<std::string, std::unique_ptr<nisaba::animation::SpringController>> controllers_;
};

// -----------------------------------------------------------------------------
// Theme Polarity & Exact VAXP Adaptive Surfaces
// -----------------------------------------------------------------------------

inline bool is_dark(const Palette& pal) noexcept {
    auto u8 = pal.win_bg.to_color_u8();
    return (static_cast<int>(u8.r) + static_cast<int>(u8.g) + static_cast<int>(u8.b)) < 384;
}

/// VAXP Card surface (`theme.secondBackground`: adapts to Dark, Light, Live Theme & window opacity).
inline nisaba::Color group_fill(const Palette& pal) noexcept {
    const float op = std::clamp(pal.surface_opacity, 0.15f, 1.0f);
    return detail::apply_surface_opacity(pal.glass_card, op);
}

inline nisaba::Color card_border(const Palette& pal) noexcept {
    auto r = pal.rim.to_color_u8();
    return nisaba::Color::from_rgba8(r.r, r.g, r.b, std::max<uint8_t>(10, static_cast<uint8_t>(r.a * 0.70f)));
}

/// Exact VAXP ListRow separator (`disabledText @ 10%` light / `30%` dark).
inline nisaba::Color row_divider(const Palette& pal) noexcept {
    return pal.separator;
}

/// Exact VAXP RowHighlight / ItemPressed hover tint.
inline nisaba::Color hover_fill(const Palette& pal) noexcept {
    return is_dark(pal)
        ? nisaba::Color::from_rgba8(255, 255, 255, 14)
        : nisaba::Color::from_rgba8(50, 50, 56, 12);
}

/// Exact VAXP SegmentedControl track (`black @ 4%` light / `white @ 6%` dark).
inline nisaba::Color recessed_fill(const Palette& pal) noexcept {
    return is_dark(pal)
        ? nisaba::Color::from_rgba8(255, 255, 255, 16)
        : nisaba::Color::from_rgba8(0, 0, 0, 11);
}

inline nisaba::Color table_header_fill(const Palette& pal) noexcept {
    return is_dark(pal)
        ? nisaba::Color::from_rgba8(255, 255, 255, 8)
        : nisaba::Color::from_rgba8(0, 0, 0, 6);
}

/// Exact VAXP ButtonBackground (tracks Dark, Light, Live Theme & window opacity).
inline nisaba::Color button_fill(const Palette& pal, bool hovered) noexcept {
    nisaba::Color base = hovered
        ? mix_color(pal.glass_card_hover, pal.ink, is_dark(pal) ? 0.08f : 0.06f)
        : pal.glass_card_hover;
    const float op = std::clamp(pal.surface_opacity, 0.15f, 1.0f);
    return detail::apply_surface_opacity(base, hovered ? std::min(1.0f, op * 1.08f) : op);
}

inline nisaba::Color button_border(const Palette& pal) noexcept {
    return pal.rim;
}

/// Modal dialog glass surface (tracks Dark, Light, Live Theme & window opacity).
inline nisaba::Color modal_surface(const Palette& pal) noexcept {
    nisaba::Color base = is_dark(pal) ? pal.sidebar_bg : pal.win_bg;
    return detail::apply_surface_opacity(base, std::clamp(pal.surface_opacity * 0.96f, 0.18f, 1.0f));
}

/// Subtle backdrop dim behind modal sheets (adapts to theme polarity & opacity).
inline nisaba::Color modal_scrim(const Palette& pal) noexcept {
    const bool dark = is_dark(pal);
    nisaba::Color tint = dark ? pal.win_bg : nisaba::Color::from_rgba8(18, 20, 26, 255);
    float alpha = dark
        ? std::clamp(0.28f + 0.34f * pal.surface_opacity, 0.24f, 0.62f)
        : std::clamp(0.16f + 0.16f * pal.surface_opacity, 0.14f, 0.32f);
    return detail::apply_surface_opacity(tint, alpha);
}

/// Exact VAXP SliderTrack (`black @ 10%` light / `white @ 30%` dark).
inline nisaba::Color slider_track(const Palette& pal) noexcept {
    return is_dark(pal)
        ? nisaba::Color::from_rgba8(255, 255, 255, 76)
        : nisaba::Color::from_rgba8(0, 0, 0, 26);
}

/// Exact VAXP SectionLabel color (`Text @ 85%`).
inline nisaba::Color section_label_color(const Palette& pal) noexcept {
    auto c = pal.ink.to_color_u8();
    return nisaba::Color::from_rgba8(c.r, c.g, c.b, 217);
}

// -----------------------------------------------------------------------------
// Layout Geometry Helpers (VAXP Full-Width 24px Page Margin)
// -----------------------------------------------------------------------------

struct ContentColumn {
    float x = 0.0f;
    float w = 720.0f;
    float pad = 24.0f;
};

/// VAXP PageContent layout: 24px horizontal page margins, filling the pane cleanly.
inline ContentColumn compute_column(const nisaba::Rect& content_rect, float u) noexcept {
    ContentColumn col;
    col.pad = 24.0f * u;
    float max_w = 920.0f * u;
    float avail = std::max(300.0f * u, content_rect.width() - col.pad * 2.0f);
    col.w = std::min(avail, max_w);
    col.x = content_rect.left() + (content_rect.width() - col.w) * 0.5f;
    return col;
}

// -----------------------------------------------------------------------------
// VAXP RowIcon Badge (`rowicon.cpp`: 6px radius, vertical 1.15x lighter gradient)
// -----------------------------------------------------------------------------

inline void draw_icon_badge(nisaba::gpu::GpuCanvas& canvas, float x, float y, float size,
                            nisaba::Color bg_col, float /*u*/) {
    float r = size * 0.25f;
    auto rect = *nisaba::Rect::from_xywh(x, y, size, size);
    auto c = bg_col.to_color_u8();
    auto scale_u8 = [](uint8_t v, float f) -> uint8_t {
        return static_cast<uint8_t>(std::clamp(static_cast<float>(v) * f + 6.0f, 0.0f, 255.0f));
    };
    nisaba::Color top_c = nisaba::Color::from_rgba8(scale_u8(c.r, 1.15f), scale_u8(c.g, 1.15f), scale_u8(c.b, 1.15f), c.a);

    if (auto grad = nisaba::LinearGradient::create(
            nisaba::Point{x, y}, nisaba::Point{x, y + size},
            {nisaba::GradientStop::create(0.0f, top_c), nisaba::GradientStop::create(1.0f, bg_col)})) {
        canvas.fill_round_rect(rect, r, r, nisaba::Paint(nisaba::Shader(*grad)));
    } else {
        canvas.fill_round_rect(rect, r, r, nisaba::Paint(bg_col));
    }
}

// -----------------------------------------------------------------------------
// VAXP Section Header & Footnote (`sections.cpp`)
// -----------------------------------------------------------------------------

inline float draw_section_header(nisaba::gpu::GpuCanvas& canvas, float x, float y,
                                 const std::string& label, const Palette& pal, float u,
                                 float rtl_width = 0.0f) {
    const float font_sz = 12.5f * u;
    float tx = x + 16.0f * u;
    if (settings::i18n::is_rtl() && rtl_width > 0.0f) {
        float tw = settings::i18n::utf8_text_width(label, font_sz);
        tx = x + rtl_width - 16.0f * u - tw;
    }
    canvas.draw_text(tx, y + 13.0f * u, label,
                     nisaba::Paint(section_label_color(pal)), font_sz, "sans");
    return 24.0f * u;
}

inline float draw_footnote(nisaba::gpu::GpuCanvas& canvas, float x, float y,
                           const std::string& text, const Palette& pal, float u,
                           float rtl_width = 0.0f) {
    const float font_sz = 11.0f * u;
    float tx = x + 16.0f * u;
    if (settings::i18n::is_rtl() && rtl_width > 0.0f) {
        float tw = settings::i18n::utf8_text_width(text, font_sz);
        tx = std::max(x + 16.0f * u, x + rtl_width - 16.0f * u - tw);
    }
    canvas.draw_text(tx, y + 13.0f * u, text,
                     nisaba::Paint(pal.faint), font_sz, "sans");
    return 22.0f * u;
}

// -----------------------------------------------------------------------------
// VAXP Card (`card.cpp`: 12px bigRadius, clean SecondBackground fill)
// -----------------------------------------------------------------------------

inline void draw_group_box(nisaba::gpu::GpuCanvas& canvas, const nisaba::Rect& rect,
                           const Palette& pal, float u) {
    float r = 12.0f * u;
    canvas.fill_round_rect(rect, r, r, nisaba::Paint(group_fill(pal)));
    canvas.stroke_round_rect(rect, r, r, nisaba::Paint(card_border(pal)), nisaba::Stroke{0.85f});
}

inline void draw_row_divider(nisaba::gpu::GpuCanvas& canvas, float card_x, float card_w,
                             float y, const Palette& pal, float u, float inset_left = 16.0f) {
    canvas.stroke_line(card_x + inset_left * u, y, card_x + card_w - 16.0f * u, y,
                       nisaba::Paint(row_divider(pal)), nisaba::Stroke{1.0f});
}

// -----------------------------------------------------------------------------
// Exact VAXP Controls (Switch, Slider, SegmentedControl, StandardButton)
// -----------------------------------------------------------------------------

/// Exact VAXP Switch (`switch.cpp`: 38x20px pill, 16px white handle, 2px margin, no border)
/// powered by `nisaba::animation::SpringController` for smooth thumb slide, subtle velocity
/// stretch, and track color crossfade.
inline void draw_switch(nisaba::gpu::GpuCanvas& canvas, float x, float y, bool active,
                        const Palette& pal, float u, std::string_view anim_key = {}) {
    float w = 38.0f * u;
    float h = 20.0f * u;
    float r = h * 0.5f;
    auto rect = *nisaba::Rect::from_xywh(x, y, w, h);

    float t = active ? 1.0f : 0.0f;
    float vel = 0.0f;
    if (!anim_key.empty()) {
        auto& ctrl = SpringPool::instance().sample(anim_key, t, vaxp_switch_spring());
        t = std::clamp(ctrl.value(), 0.0f, 1.0f);
        vel = std::abs(ctrl.velocity());
    }

    nisaba::Color track_col = mix_color(pal.switch_off, pal.mint, t);
    canvas.fill_round_rect(rect, r, r, nisaba::Paint(track_col));

    float knob_d = 16.0f * u;
    float margin = 2.0f * u;
    float stretch = std::min(1.0f, vel / 9.0f) * 2.4f * u;
    float knob_w = knob_d + stretch;
    float travel = std::max(0.0f, w - 2.0f * margin - knob_w);
    float knob_left = x + margin + travel * t;
    auto knob_r = *nisaba::Rect::from_xywh(knob_left, y + margin, knob_w, knob_d);
    canvas.fill_round_rect(knob_r, knob_d * 0.5f, knob_d * 0.5f, nisaba::Paint(nisaba::Color::WHITE));
}

/// Exact VAXP Slider (`slider.cpp`: 4px track, 20px white handle with soft drop shadow).
inline void draw_slider(nisaba::gpu::GpuCanvas& canvas, float x, float y, float w, float hit_h,
                        float progress, const Palette& pal, float u, float tick_progress = -1.0f) {
    progress = std::clamp(progress, 0.0f, 1.0f);
    float cy = y + hit_h * 0.5f;
    float trk_h = 4.0f * u;
    float trk_r = trk_h * 0.5f;
    float knob_r = 9.5f * u;

    canvas.fill_round_rect(*nisaba::Rect::from_xywh(x, cy - trk_r, w, trk_h),
                           trk_r, trk_r, nisaba::Paint(slider_track(pal)));

    if (tick_progress >= 0.0f && tick_progress <= 1.0f) {
        float tx = x + w * tick_progress;
        canvas.stroke_line(tx, cy + 10.0f * u, tx, cy + 14.0f * u,
                           nisaba::Paint(pal.muted), nisaba::Stroke{1.0f});
    }

    float usable_w = std::max(1.0f, w - knob_r * 2.0f);
    float knob_x = x + knob_r + usable_w * progress;
    float fill_w = std::max(trk_h, knob_x - x);
    canvas.fill_round_rect(*nisaba::Rect::from_xywh(x, cy - trk_r, fill_w, trk_h),
                           trk_r, trk_r, nisaba::Paint(pal.mint));

    auto knob_rect = *nisaba::Rect::from_xywh(knob_x - knob_r, cy - knob_r, knob_r * 2.0f, knob_r * 2.0f);
    nisaba::effects::DropShadow sh(0.0f, 2.0f * u, 4.0f * u, nisaba::Color::from_rgba8(0, 0, 0, is_dark(pal) ? 64 : 32));
    canvas.draw_round_rect_shadow(knob_rect, knob_r, knob_r, sh);
    canvas.fill_circle(knob_x, cy, knob_r, nisaba::Paint(nisaba::Color::WHITE));
    canvas.stroke_circle(knob_x, cy, knob_r,
                         nisaba::Paint(nisaba::Color::from_rgba8(0, 0, 0, is_dark(pal) ? 24 : 18)),
                         nisaba::Stroke{0.65f});
}

/// VAXP Center-Detent Balance Slider (-1.0 .. +1.0).
inline void draw_balance_slider(nisaba::gpu::GpuCanvas& canvas, float x, float y, float w, float hit_h,
                                float bal, const Palette& pal, float u) {
    bal = std::clamp(bal, -1.0f, 1.0f);
    float cy = y + hit_h * 0.5f;
    float trk_h = 4.0f * u;
    float trk_r = trk_h * 0.5f;
    float knob_r = 9.0f * u;

    canvas.fill_round_rect(*nisaba::Rect::from_xywh(x, cy - trk_r, w, trk_h),
                           trk_r, trk_r, nisaba::Paint(slider_track(pal)));

    float center_x = x + w * 0.5f;
    canvas.stroke_line(center_x, cy - 5.0f * u, center_x, cy + 5.0f * u,
                       nisaba::Paint(pal.muted), nisaba::Stroke{1.0f});

    float usable_w = std::max(1.0f, w - knob_r * 2.0f);
    float knob_x = x + knob_r + ((bal + 1.0f) * 0.5f) * usable_w;
    float fl = std::min(center_x, knob_x);
    float fw = std::abs(knob_x - center_x);
    if (fw > 1.0f) {
        canvas.fill_round_rect(*nisaba::Rect::from_xywh(fl, cy - trk_r, fw, trk_h),
                               trk_r, trk_r, nisaba::Paint(pal.mint));
    }

    auto knob_rect = *nisaba::Rect::from_xywh(knob_x - knob_r, cy - knob_r, knob_r * 2.0f, knob_r * 2.0f);
    nisaba::effects::DropShadow sh(0.0f, 2.0f * u, 4.0f * u, nisaba::Color::from_rgba8(0, 0, 0, is_dark(pal) ? 64 : 32));
    canvas.draw_round_rect_shadow(knob_rect, knob_r, knob_r, sh);
    canvas.fill_circle(knob_x, cy, knob_r, nisaba::Paint(nisaba::Color::WHITE));
    canvas.stroke_circle(knob_x, cy, knob_r,
                         nisaba::Paint(nisaba::Color::from_rgba8(0, 0, 0, is_dark(pal) ? 24 : 18)),
                         nisaba::Stroke{0.65f});
}

/// VAXP Inline Slider Row (LTR: label left, slider + value right; RTL: mirrored cleanly).
inline nisaba::Rect draw_inline_slider_row(nisaba::gpu::GpuCanvas& canvas,
                                           float card_x, float card_w, float ry, float row_h,
                                           const std::string& label, const std::string& value_str,
                                           float progress, const Palette& pal, float u,
                                           bool divider = true, float slider_w_ratio = 0.44f) {
    const bool rtl = settings::i18n::is_rtl();
    float ty = ry + row_h * 0.5f + 4.5f * u;
    const float lbl_sz = 13.0f * u;
    float val_area = value_str.empty() ? 0.0f : 52.0f * u;
    float sl_w = std::max(140.0f * u, (card_w - 32.0f * u) * slider_w_ratio);
    float sl_h = 22.0f * u;
    float sl_y = ry + (row_h - sl_h) * 0.5f;

    float sl_x = 0.0f;
    if (rtl) {
        float lw = settings::i18n::utf8_text_width(label, lbl_sz);
        canvas.draw_text(card_x + card_w - 16.0f * u - lw, ty, label, nisaba::Paint(pal.ink), lbl_sz, "sans");
        sl_x = card_x + 16.0f * u + val_area;
        if (!value_str.empty()) {
            canvas.draw_text(card_x + 16.0f * u, ty, value_str, nisaba::Paint(pal.faint), 12.0f * u, "sans");
        }
    } else {
        canvas.draw_text(card_x + 16.0f * u, ty, label, nisaba::Paint(pal.ink), lbl_sz, "sans");
        sl_x = card_x + card_w - 16.0f * u - val_area - sl_w;
        if (!value_str.empty()) {
            float vw = settings::i18n::utf8_text_width(value_str, 12.0f * u);
            canvas.draw_text(card_x + card_w - 16.0f * u - vw, ty, value_str,
                             nisaba::Paint(pal.faint), 12.0f * u, "sans");
        }
    }

    auto hit_r = *nisaba::Rect::from_xywh(sl_x, sl_y, sl_w, sl_h);
    draw_slider(canvas, sl_x, sl_y, sl_w, sl_h, progress, pal, u);
    if (divider) draw_row_divider(canvas, card_x, card_w, ry + row_h, pal, u);
    return hit_r;
}

/// VAXP SwitchRow (LTR: label left, Switch right; RTL: label right, Switch left).
inline nisaba::Rect draw_inline_toggle_row(nisaba::gpu::GpuCanvas& canvas,
                                           float card_x, float card_w, float ry, float row_h,
                                           const std::string& label, bool active,
                                           const Palette& pal, float u, bool divider = true) {
    const bool rtl = settings::i18n::is_rtl();
    float ty = ry + row_h * 0.5f + 4.5f * u;
    const float lbl_sz = 13.0f * u;
    float tw = 38.0f * u;
    float th = 20.0f * u;

    float sw_x = rtl ? (card_x + 16.0f * u) : (card_x + card_w - tw - 16.0f * u);
    if (rtl) {
        float lw = settings::i18n::utf8_text_width(label, lbl_sz);
        canvas.draw_text(card_x + card_w - 16.0f * u - lw, ty, label, nisaba::Paint(pal.ink), lbl_sz, "sans");
    } else {
        canvas.draw_text(card_x + 16.0f * u, ty, label, nisaba::Paint(pal.ink), lbl_sz, "sans");
    }

    auto hit_r = *nisaba::Rect::from_xywh(sw_x, ry + (row_h - th) * 0.5f, tw, th);
    draw_switch(canvas, hit_r.left(), hit_r.top(), active, pal, u, "sw:" + label);
    if (divider) draw_row_divider(canvas, card_x, card_w, ry + row_h, pal, u);
    return hit_r;
}

/// Exact VAXP StandardButton (`standardbutton.cpp` & `toolkit_colors.cpp`).
inline void draw_button(nisaba::gpu::GpuCanvas& canvas, const nisaba::Rect& rect,
                        const std::string& label, bool hovered, bool primary,
                        const Palette& pal, float u, bool destructive = false) {
    float r = std::min(10.0f * u, rect.height() * 0.36f);
    nisaba::Color bg = button_fill(pal, hovered);
    nisaba::Color fg = pal.ink;

    if (destructive) {
        if (hovered) {
            bg = pal.alert;
            fg = nisaba::Color::WHITE;
        } else {
            bg = is_dark(pal)
                ? nisaba::Color::from_rgba8(236, 84, 76, 64)
                : nisaba::Color::from_rgba8(235, 76, 70, 48);
            fg = is_dark(pal)
                ? nisaba::Color::from_rgba8(255, 89, 80, 255)
                : nisaba::Color::from_rgba8(217, 45, 32, 255);
        }
    } else if (primary) {
        bg = pal.mint;
        fg = pal.on_mint;
    }

    canvas.fill_round_rect(rect, r, r, nisaba::Paint(bg));
    if (!primary && !destructive) {
        canvas.stroke_round_rect(rect, r, r, nisaba::Paint(button_border(pal)), nisaba::Stroke{0.85f});
    }

    float font_sz = 12.2f * u;
    float est_w = settings::i18n::utf8_text_width(label, font_sz);
    float tx = rect.left() + std::max(8.0f * u, (rect.width() - est_w) * 0.5f);
    float ty = rect.top() + rect.height() * 0.5f + font_sz * 0.34f;
    canvas.draw_text(tx, ty, label, nisaba::Paint(fg), font_sz, "sans");
}

/// Exact VAXP SegmentedControl (`segmented_control.cpp`: full pill track & floating pill plate).
inline void draw_segmented_tray(nisaba::gpu::GpuCanvas& canvas, const nisaba::Rect& tray,
                                const Palette& pal, float /*u*/) {
    float r = tray.height() * 0.5f;
    canvas.fill_round_rect(tray, r, r, nisaba::Paint(recessed_fill(pal)));
}

inline void draw_segment_item(nisaba::gpu::GpuCanvas& canvas, const nisaba::Rect& rect,
                              const std::string& label, bool selected, bool hovered,
                              const Palette& pal, float u, bool accent_selected = false) {
    float r = rect.height() * 0.5f;
    if (selected) {
        nisaba::Color sel_bg = accent_selected
            ? pal.mint
            : (is_dark(pal)
                ? detail::apply_surface_opacity(mix_color(pal.glass_card_hover, pal.ink, 0.09f),
                                                std::clamp(pal.surface_opacity, 0.30f, 1.0f))
                : nisaba::Color::WHITE);
        canvas.fill_round_rect(rect, r, r, nisaba::Paint(sel_bg));
        if (!accent_selected) {
            canvas.stroke_round_rect(rect, r, r, nisaba::Paint(button_border(pal)), nisaba::Stroke{0.75f});
        }
    } else if (hovered) {
        canvas.fill_round_rect(rect, r, r, nisaba::Paint(hover_fill(pal)));
    }

    nisaba::Color fg = selected
        ? (accent_selected ? pal.on_mint : pal.ink)
        : (hovered ? pal.ink : pal.faint);
    float font_sz = 11.8f * u;
    float est_w = settings::i18n::utf8_text_width(label, font_sz);
    float tx = rect.left() + std::max(5.0f * u, (rect.width() - est_w) * 0.5f);
    float ty = rect.top() + rect.height() * 0.5f + font_sz * 0.34f;
    canvas.draw_text(tx, ty, label, nisaba::Paint(fg), font_sz, "sans");
}

/// 1:1 VAXP Physics-Animated SegmentedControl (`segmented_control.cpp`) driven by
/// `nisaba::animation::SpringController`: critically damped 0.30s glide + 8% dynamic
/// velocity stretch + drop-shadow pill plate + smooth proximity label contrast crossfade.
inline void draw_segmented_control_rects(nisaba::gpu::GpuCanvas& canvas,
                                         const nisaba::Rect& tray,
                                         const std::vector<nisaba::Rect>& item_rects,
                                         const std::vector<std::string>& labels,
                                         int selected_index,
                                         float mouse_x, float mouse_y,
                                         const Palette& pal, float u,
                                         std::string_view anim_key,
                                         bool accent_selected = false) {
    draw_segmented_tray(canvas, tray, pal, u);
    const size_t n = std::min(item_rects.size(), labels.size());
    if (n == 0) return;

    const bool has_sel = (selected_index >= 0 && selected_index < static_cast<int>(n));
    float plate_pos = has_sel ? static_cast<float>(selected_index) : 0.0f;
    float plate_vel = 0.0f;

    if (has_sel && !anim_key.empty()) {
        auto& ctrl = SpringPool::instance().sample(anim_key, static_cast<float>(selected_index), vaxp_glide_spring());
        plate_pos = std::clamp(ctrl.value(), 0.0f, static_cast<float>(n - 1));
        plate_vel = ctrl.velocity();
    }

    // 1. Subtle hover tint on non-selected hovered segments (behind gliding plate)
    for (size_t i = 0; i < n; ++i) {
        const auto& r = item_rects[i];
        bool hov = (mouse_x >= r.left() && mouse_x <= r.right() &&
                    mouse_y >= r.top() && mouse_y <= r.bottom());
        if (hov && static_cast<int>(i) != selected_index) {
            float hr = r.height() * 0.5f;
            canvas.fill_round_rect(r, hr, hr, nisaba::Paint(hover_fill(pal)));
        }
    }

    // 2. Single physics-gliding elevated pill plate with VAXP dynamic velocity stretch (kStretch = 0.08)
    if (has_sel) {
        size_t i0 = std::min(n - 1, static_cast<size_t>(std::floor(plate_pos)));
        size_t i1 = std::min(n - 1, i0 + 1);
        float frac = plate_pos - static_cast<float>(i0);

        float base_x = item_rects[i0].left() + (item_rects[i1].left() - item_rects[i0].left()) * frac;
        float base_w = item_rects[i0].width() + (item_rects[i1].width() - item_rects[i0].width()) * frac;
        float base_y = item_rects[i0].top();
        float base_h = item_rects[i0].height();

        constexpr float kOmega = 2.0f * std::numbers::pi_v<float> / 0.30f;
        constexpr float kTopSpeed = kOmega / std::numbers::e_v<float>;
        float stretch = 0.08f * std::min(1.0f, std::abs(plate_vel) / kTopSpeed);
        float grown_w = base_w * (1.0f + stretch);

        float inner_left = item_rects.front().left();
        float inner_right = item_rects.back().right();
        float px = std::clamp(base_x - (grown_w - base_w) * 0.5f,
                              inner_left, std::max(inner_left, inner_right - grown_w));
        auto plate_r = *nisaba::Rect::from_xywh(px, base_y, grown_w, base_h);
        float pr = base_h * 0.5f;

        nisaba::Color sel_bg = accent_selected
            ? pal.mint
            : (is_dark(pal)
                ? detail::apply_surface_opacity(mix_color(pal.glass_card_hover, pal.ink, 0.09f),
                                                std::clamp(pal.surface_opacity, 0.30f, 1.0f))
                : nisaba::Color::WHITE);
        canvas.fill_round_rect(plate_r, pr, pr, nisaba::Paint(sel_bg));
        if (!accent_selected) {
            canvas.stroke_round_rect(plate_r, pr, pr, nisaba::Paint(button_border(pal)), nisaba::Stroke{0.75f});
        }
    }

    // 3. Segment labels with smooth proximity contrast crossfade
    const float font_sz = 11.8f * u;
    for (size_t i = 0; i < n; ++i) {
        const auto& r = item_rects[i];
        bool hov = (mouse_x >= r.left() && mouse_x <= r.right() &&
                    mouse_y >= r.top() && mouse_y <= r.bottom());
        float prox = has_sel ? std::clamp(1.0f - std::abs(plate_pos - static_cast<float>(i)), 0.0f, 1.0f) : 0.0f;
        nisaba::Color active_fg = accent_selected ? pal.on_mint : pal.ink;
        nisaba::Color idle_fg = hov ? pal.ink : pal.faint;
        nisaba::Color fg = mix_color(idle_fg, active_fg, prox);

        float est_w = settings::i18n::utf8_text_width(labels[i], font_sz);
        float tx = r.left() + std::max(5.0f * u, (r.width() - est_w) * 0.5f);
        float ty = r.top() + r.height() * 0.5f + font_sz * 0.34f;
        canvas.draw_text(tx, ty, labels[i], nisaba::Paint(fg), font_sz, "sans");
    }
}

/// Equal-width VAXP physics-animated SegmentedControl convenience wrapper.
inline std::vector<nisaba::Rect> draw_segmented_control(nisaba::gpu::GpuCanvas& canvas,
                                                        const nisaba::Rect& tray,
                                                        const std::vector<std::string>& labels,
                                                        int selected_index,
                                                        float mouse_x, float mouse_y,
                                                        const Palette& pal, float u,
                                                        std::string_view anim_key,
                                                        bool accent_selected = false) {
    std::vector<nisaba::Rect> rects;
    if (labels.empty()) return rects;
    rects.reserve(labels.size());
    const float pad = 2.0f * u;
    const float sw = (tray.width() - pad * 2.0f) / static_cast<float>(labels.size());
    const float sh = std::max(1.0f, tray.height() - pad * 2.0f);
    for (size_t i = 0; i < labels.size(); ++i) {
        rects.push_back(*nisaba::Rect::from_xywh(tray.left() + pad + static_cast<float>(i) * sw,
                                                 tray.top() + pad, sw, sh));
    }
    draw_segmented_control_rects(canvas, tray, rects, labels, selected_index,
                                 mouse_x, mouse_y, pal, u, anim_key, accent_selected);
    return rects;
}

// -----------------------------------------------------------------------------
// Exact VAXP Appearance Preview Tile & Accent Swatch (`appearancepage.cpp`)
// -----------------------------------------------------------------------------

/// 1:1 VAXP `ImageSelectionItem` for Light / Dark / Auto appearance cards.
/// `outer_rect` is the 108x76 preview box (4px inset inside concentric blue selection ring).
inline void draw_vaxp_theme_tile(nisaba::gpu::GpuCanvas& canvas, float x, float y,
                                     float w, float h, std::string_view mode,
                                     const std::string& label, bool selected, bool hovered,
                                     const Palette& pal, float u) {
    const float inset = 4.0f * u;
    const float inner_r = 12.0f * u;
    const float outer_r = inner_r + inset;
    auto outer_rect = *nisaba::Rect::from_xywh(x, y, w, h);
    auto pic_rect = *nisaba::Rect::from_xywh(x + inset, y + inset, w - inset * 2.0f, h - inset * 2.0f);

    // 1. Concentric selection ring (2px accent blue) or subtle hover ring
    if (selected) {
        canvas.stroke_round_rect(outer_rect, outer_r, outer_r, nisaba::Paint(pal.mint), nisaba::Stroke{2.0f * u});
    } else if (hovered) {
        canvas.stroke_round_rect(outer_rect, outer_r, outer_r, nisaba::Paint(row_divider(pal)), nisaba::Stroke{1.5f * u});
    }

    // 2. Clipped miniature desktop preview (matches VAXP UI spec)
    canvas.save();
    canvas.clip_rrect(pic_rect, nisaba::BorderRadius::all(inner_r));

    const float px = pic_rect.left();
    const float py = pic_rect.top();
    const float pw = pic_rect.width();
    const float ph = pic_rect.height();

    // Soft pastel mist/peach/sage wallpaper backdrop (like VAXP's SVG thumbnail)
    if (auto bg_grad = nisaba::LinearGradient::create(
            nisaba::Point{px, py + ph}, nisaba::Point{px + pw, py},
            {
                nisaba::GradientStop::create(0.0f, nisaba::Color::from_rgba8(186, 224, 222, 255)),
                nisaba::GradientStop::create(0.45f, nisaba::Color::from_rgba8(186, 198, 204, 255)),
                nisaba::GradientStop::create(1.0f, nisaba::Color::from_rgba8(216, 188, 174, 255)),
            })) {
        canvas.fill_rect(pic_rect, nisaba::Paint(nisaba::Shader(*bg_grad)));
    } else {
        canvas.fill_rect(pic_rect, nisaba::Paint(nisaba::Color::from_rgba8(190, 206, 210, 255)));
    }
    // Soft warm sunrise dome in upper-center of wallpaper
    canvas.fill_circle(px + pw * 0.48f, py + ph * 0.34f, pw * 0.28f,
                       nisaba::Paint(nisaba::Color::from_rgba8(232, 196, 176, 145)));

    const bool is_dark_tile = (mode == "dark");
    const bool is_auto_tile = (mode == "live" || mode == "auto");

    if (is_dark_tile) {
        canvas.fill_rect(pic_rect, nisaba::Paint(nisaba::Color::from_rgba8(0, 0, 0, 32)));
    } else if (is_auto_tile) {
        nisaba::PathBuilder shade_pb;
        shade_pb.move_to(px + pw * 0.54f, py);
        shade_pb.line_to(px + pw, py);
        shade_pb.line_to(px + pw, py + ph);
        shade_pb.line_to(px + pw * 0.38f, py + ph);
        shade_pb.close();
        if (auto p = shade_pb.finish()) {
            canvas.fill_path(*p, nisaba::Paint(nisaba::Color::from_rgba8(0, 0, 0, 28)));
        }
    }

    // Miniature VAXP window anchored at bottom-right (21% left, 26% top, 8px corner radius)
    const float wx = px + pw * 0.21f;
    const float wy = py + ph * 0.265f;
    const float ww = pw - (wx - px) + 12.0f * u;
    const float wh = ph - (wy - py) + 12.0f * u;
    auto win_r = *nisaba::Rect::from_xywh(wx, wy, ww, wh);
    const float wr = 8.0f * u;

    const nisaba::Color light_win = nisaba::Color::from_rgba8(243, 244, 249, 255); // #F3F4F9
    const nisaba::Color dark_win  = nisaba::Color::from_rgba8(28, 28, 29, 255);    // #1C1C1D
    const nisaba::Color light_dot = nisaba::Color::from_rgba8(50, 50, 56, 54);
    const nisaba::Color dark_dot  = nisaba::Color::from_rgba8(255, 255, 255, 78);

    canvas.fill_round_rect(win_r, wr, wr, nisaba::Paint(is_dark_tile ? dark_win : light_win));

    if (is_auto_tile) {
        // Exact diagonal dark half from auto_mode.svg
        nisaba::PathBuilder split_pb;
        split_pb.move_to(px + pw * 0.498f, wy);
        split_pb.line_to(px + pw + 2.0f, wy);
        split_pb.line_to(px + pw + 2.0f, py + ph + 2.0f);
        split_pb.line_to(px + pw * 0.38f, py + ph + 2.0f);
        split_pb.close();
        if (auto p = split_pb.finish()) {
            canvas.fill_path(*p, nisaba::Paint(dark_win));
        }
    }

    // Three subtle circular VAXP window control dots
    const float dot_r = 2.8f * u;
    const float dot_y = wy + 10.0f * u;
    const float dot_x0 = wx + 9.0f * u;
    const float dot_step = 9.5f * u;
    for (int d = 0; d < 3; ++d) {
        float dx = dot_x0 + static_cast<float>(d) * dot_step;
        nisaba::Color dcol = is_dark_tile ? dark_dot : light_dot;
        if (is_auto_tile && d == 2) dcol = dark_dot;
        canvas.fill_circle(dx, dot_y, dot_r, nisaba::Paint(dcol));
    }

    canvas.restore();

    // Subtle hairline inside unselected thumbnail
    if (!selected) {
        canvas.stroke_round_rect(pic_rect, inner_r, inner_r, nisaba::Paint(card_border(pal)), nisaba::Stroke{0.8f});
    }

    // Centered label beneath thumbnail (blue when selected, ink when unselected)
    float font_sz = 12.2f * u;
    float lw = settings::i18n::utf8_text_width(label, font_sz);
    canvas.draw_text(x + (w - lw) * 0.5f, y + h + 18.0f * u, label,
                     nisaba::Paint(selected ? pal.mint : pal.ink), font_sz, "sans");
}

/// 1:1 VAXP preview tile matching `draw_vaxp_theme_tile` for Launcher Style thumbnails.
/// Uses the identical 4px inset concentric selection ring, 12px inner radius, soft wallpaper
/// backdrop, crisp architectural wireframe per launcher layout, and centered label below.
inline void draw_vaxp_launcher_tile(nisaba::gpu::GpuCanvas& canvas, float x, float y,
                                    float w, float h, std::string_view style_id,
                                    const std::string& label, bool selected, bool hovered,
                                    const Palette& pal, float u) {
    const float inset = 4.0f * u;
    const float inner_r = 12.0f * u;
    const float outer_r = inner_r + inset;
    auto outer_rect = *nisaba::Rect::from_xywh(x, y, w, h);
    auto pic_rect = *nisaba::Rect::from_xywh(x + inset, y + inset, w - inset * 2.0f, h - inset * 2.0f);

    // 1. Concentric selection ring (2px accent) or subtle hover ring
    if (selected) {
        canvas.stroke_round_rect(outer_rect, outer_r, outer_r, nisaba::Paint(pal.mint), nisaba::Stroke{2.0f * u});
    } else if (hovered) {
        canvas.stroke_round_rect(outer_rect, outer_r, outer_r, nisaba::Paint(row_divider(pal)), nisaba::Stroke{1.5f * u});
    }

    // 2. Clipped miniature desktop preview
    canvas.save();
    canvas.clip_rrect(pic_rect, nisaba::BorderRadius::all(inner_r));

    const float px = pic_rect.left();
    const float py = pic_rect.top();
    const float pw = pic_rect.width();
    const float ph = pic_rect.height();
    const bool dark = is_dark(pal);

    // Matching VAXP pastel mist/peach/sage wallpaper backdrop
    if (auto bg_grad = nisaba::LinearGradient::create(
            nisaba::Point{px, py + ph}, nisaba::Point{px + pw, py},
            {
                nisaba::GradientStop::create(0.0f, nisaba::Color::from_rgba8(186, 224, 222, 255)),
                nisaba::GradientStop::create(0.45f, nisaba::Color::from_rgba8(186, 198, 204, 255)),
                nisaba::GradientStop::create(1.0f, nisaba::Color::from_rgba8(216, 188, 174, 255)),
            })) {
        canvas.fill_rect(pic_rect, nisaba::Paint(nisaba::Shader(*bg_grad)));
    } else {
        canvas.fill_rect(pic_rect, nisaba::Paint(nisaba::Color::from_rgba8(190, 206, 210, 255)));
    }
    canvas.fill_circle(px + pw * 0.48f, py + ph * 0.34f, pw * 0.28f,
                       nisaba::Paint(nisaba::Color::from_rgba8(232, 196, 176, 145)));
    if (dark) {
        canvas.fill_rect(pic_rect, nisaba::Paint(nisaba::Color::from_rgba8(12, 14, 18, 92)));
    }

    // Surface & glyph tokens matching current theme polarity
    const nisaba::Color surf = dark ? nisaba::Color::from_rgba8(24, 26, 30, 228)
                                    : nisaba::Color::from_rgba8(248, 249, 252, 232);
    const nisaba::Color surf_alt = dark ? nisaba::Color::from_rgba8(38, 41, 48, 235)
                                        : nisaba::Color::from_rgba8(233, 236, 243, 240);
    const nisaba::Color surf_rim = dark ? nisaba::Color::from_rgba8(255, 255, 255, 34)
                                        : nisaba::Color::from_rgba8(0, 0, 0, 24);
    const nisaba::Color item_col = dark ? nisaba::Color::from_rgba8(235, 240, 248, 155)
                                        : nisaba::Color::from_rgba8(55, 62, 74, 130);
    const nisaba::Color item_dim = dark ? nisaba::Color::from_rgba8(235, 240, 248, 72)
                                        : nisaba::Color::from_rgba8(55, 62, 74, 62);
    const nisaba::Color acc = pal.mint;
    auto acc_soft = acc;
    acc_soft.apply_opacity(0.42f);

    auto draw_panel = [&](float rx, float ry, float rw, float rh, float rr) {
        auto r = *nisaba::Rect::from_xywh(rx, ry, rw, rh);
        canvas.fill_round_rect(r, rr, rr, nisaba::Paint(surf));
        canvas.stroke_round_rect(r, rr, rr, nisaba::Paint(surf_rim), nisaba::Stroke{0.8f * u});
    };
    auto draw_pill = [&](float rx, float ry, float rw, float rh, nisaba::Color c) {
        float rr = rh * 0.5f;
        canvas.fill_round_rect(*nisaba::Rect::from_xywh(rx, ry, rw, rh), rr, rr, nisaba::Paint(c));
    };
    auto draw_icon_grid = [&](float gx, float gy, float gw, float gh, int cols, int rows, float r_ico, bool accent_first) {
        const float cw = gw / static_cast<float>(cols);
        const float ch = gh / static_cast<float>(rows);
        const float sz = std::max(2.5f * u, std::min(cw, ch) * 0.56f);
        for (int row = 0; row < rows; ++row) {
            for (int col = 0; col < cols; ++col) {
                float ix = gx + (static_cast<float>(col) + 0.5f) * cw - sz * 0.5f;
                float iy = gy + (static_cast<float>(row) + 0.5f) * ch - sz * 0.5f;
                nisaba::Color c = (accent_first && row == 0 && col == 0) ? acc : item_col;
                canvas.fill_round_rect(*nisaba::Rect::from_xywh(ix, iy, sz, sz), r_ico, r_ico, nisaba::Paint(c));
            }
        }
    };
    auto draw_rows = [&](float lx, float ly, float lw, float lh, int count, bool accent_first) {
        const float step = lh / static_cast<float>(count);
        const float rh = std::max(2.5f * u, step * 0.68f);
        for (int i = 0; i < count; ++i) {
            float ry = ly + static_cast<float>(i) * step;
            auto r = *nisaba::Rect::from_xywh(lx, ry, lw, rh);
            canvas.fill_round_rect(r, 2.0f * u, 2.0f * u, nisaba::Paint((accent_first && i == 0) ? acc_soft : surf_alt));
            canvas.fill_round_rect(*nisaba::Rect::from_xywh(lx + 2.5f * u, ry + rh * 0.25f, rh * 0.5f, rh * 0.5f),
                                   1.2f * u, 1.2f * u, nisaba::Paint((accent_first && i == 0) ? acc : item_col));
            canvas.fill_round_rect(*nisaba::Rect::from_xywh(lx + rh + 3.0f * u, ry + rh * 0.36f, lw * 0.45f, rh * 0.28f),
                                   1.0f * u, 1.0f * u, nisaba::Paint(item_dim));
        }
    };

    if (style_id == "fullscreen_classic") {
        canvas.fill_rect(pic_rect, nisaba::Paint(dark ? nisaba::Color::from_rgba8(14, 16, 20, 145)
                                                      : nisaba::Color::from_rgba8(244, 246, 250, 155)));
        draw_pill(px + pw * 0.28f, py + 7.0f * u, pw * 0.44f, 6.0f * u, surf_alt);
        draw_icon_grid(px + 10.0f * u, py + 17.0f * u, pw - 20.0f * u, ph - 29.0f * u, 5, 3, 2.2f * u, false);
        for (int d = 0; d < 3; ++d) {
            float dx = px + pw * 0.5f + static_cast<float>(d - 1) * 5.0f * u;
            canvas.fill_circle(dx, py + ph - 6.0f * u, 1.4f * u, nisaba::Paint(d == 0 ? acc : item_dim));
        }
    } else if (style_id == "fullscreen_hub") {
        canvas.fill_rect(pic_rect, nisaba::Paint(dark ? nisaba::Color::from_rgba8(14, 16, 20, 140)
                                                      : nisaba::Color::from_rgba8(244, 246, 250, 150)));
        // Left full-height sidebar panel + flush-left active indicator
        canvas.fill_rect(*nisaba::Rect::from_xywh(px, py, pw * 0.21f, ph), nisaba::Paint(surf));
        canvas.fill_round_rect(*nisaba::Rect::from_xywh(px, py + 10.0f * u, 2.0f * u, 7.0f * u),
                               1.0f * u, 1.0f * u, nisaba::Paint(acc));
        for (int i = 0; i < 4; ++i) {
            draw_pill(px + 5.0f * u, py + (12.0f + static_cast<float>(i) * 8.5f) * u,
                      pw * 0.12f, 2.6f * u, i == 0 ? item_col : item_dim);
        }
        // Center capsule search + 2-row Quick Access
        const float cx0 = px + pw * 0.24f;
        const float cw = pw * 0.48f;
        draw_pill(cx0 + cw * 0.16f, py + 8.0f * u, cw * 0.68f, 6.0f * u, surf_alt);
        draw_icon_grid(cx0 + 2.0f * u, py + 20.0f * u, cw - 4.0f * u, ph - 30.0f * u, 4, 2, 2.2f * u, true);
        // Right floating glass island
        draw_panel(px + pw * 0.74f, py + 5.0f * u, pw * 0.22f, ph - 10.0f * u, 5.0f * u);
        canvas.fill_circle(px + pw * 0.85f, py + ph * 0.50f, 5.5f * u, nisaba::Paint(acc_soft));
    } else if (style_id == "fullscreen_bento") {
        canvas.fill_rect(pic_rect, nisaba::Paint(dark ? nisaba::Color::from_rgba8(14, 16, 20, 145)
                                                      : nisaba::Color::from_rgba8(244, 246, 250, 155)));
        draw_pill(px + 9.0f * u, py + 7.0f * u, pw * 0.48f, 6.0f * u, surf_alt);
        const float gx = px + 9.0f * u, gy = py + 18.0f * u;
        const float cw = (pw - 24.0f * u) / 3.0f, ch = (ph - 29.0f * u) / 2.0f;
        for (int r = 0; r < 2; ++r) {
            for (int c = 0; c < 3; ++c) {
                float bx = gx + static_cast<float>(c) * (cw + 3.0f * u);
                float by = gy + static_cast<float>(r) * (ch + 3.0f * u);
                draw_panel(bx, by, cw, ch, 3.5f * u);
                canvas.fill_round_rect(*nisaba::Rect::from_xywh(bx + 3.0f * u, by + ch * 0.28f, ch * 0.44f, ch * 0.44f),
                                       1.5f * u, 1.5f * u, nisaba::Paint((r == 0 && c == 0) ? acc : item_col));
            }
        }
    } else if (style_id == "fullscreen_compact") {
        canvas.fill_rect(pic_rect, nisaba::Paint(dark ? nisaba::Color::from_rgba8(14, 16, 20, 145)
                                                      : nisaba::Color::from_rgba8(244, 246, 250, 155)));
        draw_pill(px + pw * 0.26f, py + 6.0f * u, pw * 0.48f, 5.5f * u, surf_alt);
        draw_icon_grid(px + 7.0f * u, py + 15.0f * u, pw - 14.0f * u, ph - 21.0f * u, 6, 4, 1.6f * u, false);
    } else if (style_id == "fullscreen_editorial") {
        canvas.fill_rect(pic_rect, nisaba::Paint(dark ? nisaba::Color::from_rgba8(14, 16, 20, 140)
                                                      : nisaba::Color::from_rgba8(244, 246, 250, 150)));
        draw_panel(px + 5.0f * u, py + 5.0f * u, pw * 0.30f, ph - 10.0f * u, 5.0f * u);
        draw_pill(px + 8.5f * u, py + 11.0f * u, pw * 0.19f, 4.0f * u, acc);
        draw_pill(px + 8.5f * u, py + 19.0f * u, pw * 0.23f, 5.0f * u, surf_alt);
        draw_icon_grid(px + pw * 0.39f, py + 9.0f * u, pw * 0.56f, ph - 16.0f * u, 4, 3, 2.0f * u, false);
    } else if (style_id == "spotlight_command") {
        const float cw = pw * 0.72f, ch = ph * 0.74f;
        const float cx = px + (pw - cw) * 0.5f, cy = py + (ph - ch) * 0.5f;
        draw_panel(cx, cy, cw, ch, 6.0f * u);
        draw_pill(cx + 5.0f * u, cy + 5.0f * u, cw - 10.0f * u, 6.5f * u, surf_alt);
        draw_rows(cx + 5.0f * u, cy + 15.0f * u, cw - 10.0f * u, ch - 19.0f * u, 4, true);
    } else if (style_id == "rofi_banner") {
        const float cw = pw * 0.74f, ch = ph * 0.78f;
        const float cx = px + (pw - cw) * 0.5f, cy = py + (ph - ch) * 0.5f;
        draw_panel(cx, cy, cw, ch, 6.0f * u);
        auto ban = *nisaba::Rect::from_xywh(cx + 3.0f * u, cy + 3.0f * u, cw - 6.0f * u, ch * 0.36f);
        canvas.fill_round_rect(ban, 4.0f * u, 4.0f * u, nisaba::Paint(acc_soft));
        draw_pill(ban.left() + 4.0f * u, ban.bottom() - 7.5f * u, ban.width() - 8.0f * u, 5.0f * u, surf);
        draw_rows(cx + 4.0f * u, ban.bottom() + 4.0f * u, (cw - 11.0f * u) * 0.5f, ch * 0.52f, 3, true);
        draw_rows(cx + 7.0f * u + (cw - 11.0f * u) * 0.5f, ban.bottom() + 4.0f * u, (cw - 11.0f * u) * 0.5f, ch * 0.52f, 3, false);
    } else if (style_id == "rofi_sidebar") {
        const float cw = pw * 0.78f, ch = ph * 0.76f;
        const float cx = px + (pw - cw) * 0.5f, cy = py + (ph - ch) * 0.5f;
        draw_panel(cx, cy, cw, ch, 6.0f * u);
        auto art = *nisaba::Rect::from_xywh(cx + 3.0f * u, cy + 3.0f * u, cw * 0.34f, ch - 6.0f * u);
        canvas.fill_round_rect(art, 4.0f * u, 4.0f * u, nisaba::Paint(acc_soft));
        const float rx = art.right() + 4.0f * u;
        const float rw = cx + cw - rx - 4.0f * u;
        draw_pill(rx, cy + 5.0f * u, rw, 5.5f * u, surf_alt);
        draw_rows(rx, cy + 13.5f * u, rw, ch - 18.0f * u, 4, true);
    } else if (style_id == "raycast_split") {
        const float cw = pw * 0.82f, ch = ph * 0.74f;
        const float cx = px + (pw - cw) * 0.5f, cy = py + (ph - ch) * 0.5f;
        draw_panel(cx, cy, cw, ch, 6.0f * u);
        draw_pill(cx + 5.0f * u, cy + 5.0f * u, cw - 10.0f * u, 6.0f * u, surf_alt);
        const float lw = (cw - 14.0f * u) * 0.54f;
        draw_rows(cx + 5.0f * u, cy + 14.5f * u, lw, ch - 19.0f * u, 4, true);
        auto insp = *nisaba::Rect::from_xywh(cx + 9.0f * u + lw, cy + 14.5f * u, cw - 14.0f * u - lw, ch - 19.5f * u);
        canvas.fill_round_rect(insp, 4.0f * u, 4.0f * u, nisaba::Paint(surf_alt));
        canvas.fill_round_rect(*nisaba::Rect::from_xywh(insp.left() + insp.width() * 0.28f, insp.top() + 5.0f * u,
                                                        insp.width() * 0.44f, insp.width() * 0.44f),
                               3.0f * u, 3.0f * u, nisaba::Paint(acc));
    } else if (style_id == "start_menu_center") {
        const float cw = pw * 0.66f, ch = ph * 0.72f;
        const float cx = px + (pw - cw) * 0.5f, cy = py + ph - ch - 7.0f * u;
        draw_panel(cx, cy, cw, ch, 6.0f * u);
        draw_pill(cx + 5.0f * u, cy + 5.0f * u, cw - 10.0f * u, 5.5f * u, surf_alt);
        draw_icon_grid(cx + 5.0f * u, cy + 13.0f * u, cw - 10.0f * u, ch - 18.0f * u, 4, 2, 2.0f * u, false);
        draw_pill(px + pw * 0.35f, py + ph - 4.5f * u, pw * 0.30f, 2.8f * u, surf);
    } else if (style_id == "start_menu_left") {
        const float cw = pw * 0.54f, ch = ph * 0.74f;
        const float cx = px + 6.0f * u, cy = py + ph - ch - 7.0f * u;
        draw_panel(cx, cy, cw, ch, 6.0f * u);
        draw_icon_grid(cx + 4.0f * u, cy + 6.0f * u, cw - 8.0f * u, ch - 18.0f * u, 3, 2, 2.0f * u, true);
        draw_pill(cx + 4.0f * u, cy + ch - 9.0f * u, cw - 8.0f * u, 5.5f * u, surf_alt);
        draw_pill(px + 6.0f * u, py + ph - 4.5f * u, pw * 0.28f, 2.8f * u, surf);
    } else if (style_id == "floating_pill_grid") {
        const float cw = pw * 0.76f, ch = ph * 0.68f;
        const float cx = px + (pw - cw) * 0.5f, cy = py + (ph - ch) * 0.5f;
        draw_panel(cx, cy, cw, ch, 9.0f * u);
        draw_pill(cx + 7.0f * u, cy + 5.5f * u, cw - 14.0f * u, 5.5f * u, surf_alt);
        draw_icon_grid(cx + 6.0f * u, cy + 13.5f * u, cw - 12.0f * u, ch - 18.5f * u, 4, 2, 2.2f * u, false);
    } else if (style_id == "minimal_list_card") {
        const float cw = pw * 0.50f, ch = ph * 0.78f;
        const float cx = px + (pw - cw) * 0.5f, cy = py + (ph - ch) * 0.5f;
        draw_panel(cx, cy, cw, ch, 6.0f * u);
        draw_pill(cx + 4.0f * u, cy + 4.5f * u, cw - 8.0f * u, 5.5f * u, surf_alt);
        draw_rows(cx + 4.0f * u, cy + 13.0f * u, cw - 8.0f * u, ch - 17.0f * u, 4, true);
    } else if (style_id == "blade_left") {
        const float cw = pw * 0.42f;
        draw_panel(px + 4.0f * u, py + 4.0f * u, cw, ph - 8.0f * u, 5.0f * u);
        draw_pill(px + 7.5f * u, py + 8.5f * u, cw - 7.0f * u, 5.0f * u, surf_alt);
        draw_icon_grid(px + 7.5f * u, py + 16.5f * u, cw - 7.0f * u, ph - 24.0f * u, 2, 3, 2.0f * u, true);
    } else if (style_id == "blade_right") {
        const float cw = pw * 0.42f;
        const float cx = px + pw - cw - 4.0f * u;
        draw_panel(cx, py + 4.0f * u, cw, ph - 8.0f * u, 5.0f * u);
        draw_pill(cx + 3.5f * u, py + 8.5f * u, cw - 7.0f * u, 5.0f * u, surf_alt);
        draw_rows(cx + 3.5f * u, py + 16.5f * u, cw - 7.0f * u, ph - 24.0f * u, 4, true);
    } else if (style_id == "top_ribbon") {
        const float ch = ph * 0.56f;
        draw_panel(px + 5.0f * u, py + 4.0f * u, pw - 10.0f * u, ch, 5.5f * u);
        draw_pill(px + 10.0f * u, py + 8.0f * u, pw * 0.40f, 5.0f * u, surf_alt);
        draw_icon_grid(px + 9.0f * u, py + 15.0f * u, pw - 18.0f * u, ch - 14.0f * u, 5, 2, 1.8f * u, false);
    } else {
        // cyber_terminal (sharp HUD box + accent corner ticks)
        const float cw = pw * 0.72f, ch = ph * 0.74f;
        const float cx = px + (pw - cw) * 0.5f, cy = py + (ph - ch) * 0.5f;
        auto box = *nisaba::Rect::from_xywh(cx, cy, cw, ch);
        canvas.fill_rect(box, nisaba::Paint(nisaba::Color::from_rgba8(14, 18, 24, 240)));
        canvas.stroke_rect(box, nisaba::Paint(acc), nisaba::Stroke{1.0f * u});
        canvas.fill_rect(*nisaba::Rect::from_xywh(cx + 4.0f * u, cy + 5.0f * u, cw - 8.0f * u, 5.5f * u),
                         nisaba::Paint(nisaba::Color::from_rgba8(28, 36, 46, 255)));
        canvas.fill_rect(*nisaba::Rect::from_xywh(cx + 6.0f * u, cy + 6.8f * u, 4.0f * u, 2.0f * u),
                         nisaba::Paint(acc));
        draw_rows(cx + 4.0f * u, cy + 13.5f * u, cw - 8.0f * u, ch - 18.0f * u, 4, true);
    }

    canvas.restore();

    // Subtle hairline inside unselected thumbnail
    if (!selected) {
        canvas.stroke_round_rect(pic_rect, inner_r, inner_r, nisaba::Paint(card_border(pal)), nisaba::Stroke{0.8f});
    }

    // Centered label beneath thumbnail (accent when selected, ink when unselected)
    const float font_sz = 11.4f * u;
    const float lw = settings::i18n::utf8_text_width(label, font_sz);
    canvas.draw_text(x + (w - lw) * 0.5f, y + h + 17.5f * u, label,
                     nisaba::Paint(selected ? pal.mint : pal.ink), font_sz, "sans");
}

/// Native VAXP Lock Screen Style Preview Tile (108x76 wireframe thumbnail + centered label).
inline void draw_vaxp_lock_tile(nisaba::gpu::GpuCanvas& canvas, float x, float y, float w, float h,
                                std::string_view style_id, const std::string& label,
                                bool selected, bool hovered, const Palette& pal, float u) {
    const float outer_r = 12.0f * u;
    const float inner_pad = 3.0f * u;
    const float inner_r = 9.0f * u;
    auto outer_rect = *nisaba::Rect::from_xywh(x, y, w, h);
    auto pic_rect = *nisaba::Rect::from_xywh(x + inner_pad, y + inner_pad,
                                             w - inner_pad * 2.0f, h - inner_pad * 2.0f);

    // 1. Selection / hover outer ring
    if (selected) {
        canvas.stroke_round_rect(outer_rect, outer_r, outer_r, nisaba::Paint(pal.mint), nisaba::Stroke{2.5f * u});
    } else if (hovered) {
        canvas.stroke_round_rect(outer_rect, outer_r, outer_r, nisaba::Paint(row_divider(pal)), nisaba::Stroke{1.5f * u});
    }

    // 2. Clipped miniature lock screen preview
    canvas.save();
    canvas.clip_rrect(pic_rect, nisaba::BorderRadius::all(inner_r));

    const float px = pic_rect.left();
    const float py = pic_rect.top();
    const float pw = pic_rect.width();
    const float ph = pic_rect.height();
    const bool dark = is_dark(pal);

    // Scenic backdrop matching VAXP theme tiles
    if (auto bg_grad = nisaba::LinearGradient::create(
            nisaba::Point{px, py + ph}, nisaba::Point{px + pw, py},
            {
                nisaba::GradientStop::create(0.0f, nisaba::Color::from_rgba8(146, 184, 210, 255)),
                nisaba::GradientStop::create(0.50f, nisaba::Color::from_rgba8(168, 174, 206, 255)),
                nisaba::GradientStop::create(1.0f, nisaba::Color::from_rgba8(212, 178, 174, 255)),
            })) {
        canvas.fill_rect(pic_rect, nisaba::Paint(nisaba::Shader(*bg_grad)));
    } else {
        canvas.fill_rect(pic_rect, nisaba::Paint(nisaba::Color::from_rgba8(168, 178, 204, 255)));
    }
    canvas.fill_circle(px + pw * 0.52f, py + ph * 0.30f, pw * 0.30f,
                       nisaba::Paint(nisaba::Color::from_rgba8(236, 198, 182, 125)));
    if (dark) {
        canvas.fill_rect(pic_rect, nisaba::Paint(nisaba::Color::from_rgba8(12, 14, 20, 108)));
    }

    const nisaba::Color surf = dark ? nisaba::Color::from_rgba8(22, 24, 30, 224)
                                    : nisaba::Color::from_rgba8(248, 249, 252, 228);
    const nisaba::Color surf_alt = dark ? nisaba::Color::from_rgba8(38, 42, 50, 232)
                                        : nisaba::Color::from_rgba8(232, 236, 244, 236);
    const nisaba::Color surf_rim = dark ? nisaba::Color::from_rgba8(255, 255, 255, 36)
                                        : nisaba::Color::from_rgba8(0, 0, 0, 26);
    const nisaba::Color item_col = dark ? nisaba::Color::from_rgba8(240, 244, 252, 220)
                                        : nisaba::Color::from_rgba8(42, 48, 60, 205);
    const nisaba::Color item_dim = dark ? nisaba::Color::from_rgba8(235, 240, 248, 95)
                                        : nisaba::Color::from_rgba8(55, 62, 74, 85);
    const nisaba::Color acc = pal.mint;
    auto acc_soft = acc;
    acc_soft.apply_opacity(0.40f);

    auto draw_panel = [&](float rx, float ry, float rw, float rh, float rr) {
        auto r = *nisaba::Rect::from_xywh(rx, ry, rw, rh);
        canvas.fill_round_rect(r, rr, rr, nisaba::Paint(surf));
        canvas.stroke_round_rect(r, rr, rr, nisaba::Paint(surf_rim), nisaba::Stroke{0.8f * u});
    };
    auto draw_pill = [&](float rx, float ry, float rw, float rh, nisaba::Color c) {
        float rr = rh * 0.5f;
        canvas.fill_round_rect(*nisaba::Rect::from_xywh(rx, ry, rw, rh), rr, rr, nisaba::Paint(c));
    };

    if (style_id == "classic_glass") {
        // Top-center hero clock bars + bottom-center docked glass card + bottom-left pills
        draw_pill(px + pw * 0.30f, py + 11.0f * u, pw * 0.40f, 8.0f * u, item_col);
        draw_pill(px + pw * 0.37f, py + 22.0f * u, pw * 0.26f, 2.5f * u, item_dim);
        draw_panel(px + pw * 0.28f, py + ph * 0.56f, pw * 0.44f, ph * 0.48f, 6.0f * u);
        canvas.fill_circle(px + pw * 0.50f, py + ph * 0.72f, 5.0f * u, nisaba::Paint(acc_soft));
        draw_pill(px + pw * 0.38f, py + ph * 0.85f, pw * 0.24f, 3.0f * u, item_dim);
        draw_panel(px + 5.0f * u, py + ph - 12.0f * u, pw * 0.19f, 7.0f * u, 2.5f * u);
        draw_panel(px + 5.0f * u, py + ph - 21.0f * u, pw * 0.19f, 7.0f * u, 2.5f * u);
    } else if (style_id == "editorial_poster") {
        // Oversized stacked top-left poster clock + vertical accent bar + lower-right auth card
        draw_pill(px + 8.0f * u, py + 8.0f * u, 22.0f * u, 11.0f * u, item_col);
        draw_pill(px + 8.0f * u, py + 21.0f * u, 22.0f * u, 11.0f * u, acc);
        canvas.fill_round_rect(*nisaba::Rect::from_xywh(px + 34.0f * u, py + 10.0f * u, 2.0f * u, 20.0f * u),
                               1.0f * u, 1.0f * u, nisaba::Paint(acc));
        draw_pill(px + 39.0f * u, py + 13.0f * u, 20.0f * u, 3.0f * u, item_col);
        draw_pill(px + 39.0f * u, py + 20.0f * u, 14.0f * u, 2.5f * u, item_dim);
        draw_panel(px + pw * 0.46f, py + ph * 0.50f, pw * 0.46f, ph * 0.36f, 6.0f * u);
        canvas.fill_circle(px + pw * 0.55f, py + ph * 0.68f, 4.5f * u, nisaba::Paint(acc_soft));
        draw_pill(px + pw * 0.64f, py + ph * 0.65f, pw * 0.22f, 4.0f * u, surf_alt);
    } else if (style_id == "zen_analog") {
        // Centered mechanical analog watch dial + hands + calm bottom capsule
        const float cx = px + pw * 0.50f;
        const float cy = py + ph * 0.38f;
        const float r = 16.5f * u;
        canvas.fill_circle(cx, cy, r, nisaba::Paint(surf));
        canvas.stroke_circle(cx, cy, r, nisaba::Paint(surf_rim), nisaba::Stroke{1.2f * u});
        nisaba::PathBuilder h1;
        h1.move_to(cx, cy);
        h1.line_to(cx - 5.0f * u, cy - 7.0f * u);
        if (auto p = h1.finish()) canvas.stroke_path(*p, nisaba::Paint(item_col), nisaba::Stroke{1.6f * u});
        nisaba::PathBuilder h2;
        h2.move_to(cx, cy);
        h2.line_to(cx + 8.5f * u, cy - 3.5f * u);
        if (auto p = h2.finish()) canvas.stroke_path(*p, nisaba::Paint(acc), nisaba::Stroke{1.2f * u});
        canvas.fill_circle(cx, cy, 1.8f * u, nisaba::Paint(acc));
        draw_panel(px + pw * 0.22f, py + ph * 0.72f, pw * 0.56f, 13.0f * u, 6.5f * u);
        canvas.fill_circle(px + pw * 0.30f, py + ph * 0.72f + 6.5f * u, 3.8f * u, nisaba::Paint(acc_soft));
        draw_pill(px + pw * 0.38f, py + ph * 0.72f + 4.8f * u, pw * 0.32f, 3.2f * u, item_dim);
    } else if (style_id == "bento_dashboard") {
        // 2x2 asymmetric Bento grid
        const float gx = px + 9.0f * u;
        const float gy = py + 11.0f * u;
        const float gw = pw - 18.0f * u;
        const float gh = ph - 22.0f * u;
        const float gap = 4.0f * u;
        const float r1h = gh * 0.44f;
        const float r2h = gh - r1h - gap;
        draw_panel(gx, gy, gw * 0.58f, r1h, 4.5f * u);
        draw_pill(gx + 5.0f * u, gy + 6.0f * u, gw * 0.34f, 6.0f * u, item_col);
        draw_panel(gx + gw * 0.58f + gap, gy, gw * 0.42f - gap, r1h, 4.5f * u);
        canvas.fill_circle(gx + gw * 0.78f, gy + r1h * 0.5f, 4.0f * u, nisaba::Paint(acc_soft));
        draw_panel(gx, gy + r1h + gap, gw * 0.42f, r2h, 4.5f * u);
        draw_panel(gx + gw * 0.42f + gap, gy + r1h + gap, gw * 0.58f - gap, r2h, 4.5f * u);
        canvas.fill_circle(gx + gw * 0.55f, gy + r1h + gap + r2h * 0.5f, 4.5f * u, nisaba::Paint(acc));
    } else if (style_id == "sidebar_blade") {
        // Full-height left glass rail + unobstructed right wallpaper + bottom-right clock
        canvas.fill_rect(*nisaba::Rect::from_xywh(px, py, pw * 0.32f, ph), nisaba::Paint(surf));
        canvas.fill_rect(*nisaba::Rect::from_xywh(px + pw * 0.32f, py, 1.0f * u, ph), nisaba::Paint(surf_rim));
        draw_pill(px + 5.0f * u, py + 8.0f * u, pw * 0.22f, 6.0f * u, surf_alt);
        canvas.fill_circle(px + pw * 0.16f, py + ph * 0.44f, 6.0f * u, nisaba::Paint(acc_soft));
        draw_pill(px + 5.0f * u, py + ph * 0.59f, pw * 0.22f, 4.0f * u, item_dim);
        draw_pill(px + 5.0f * u, py + ph - 13.0f * u, pw * 0.22f, 7.0f * u, surf_alt);
        // Giant bottom-right clock
        draw_pill(px + pw * 0.52f, py + ph * 0.56f, pw * 0.40f, 9.0f * u, item_col);
        draw_pill(px + pw * 0.62f, py + ph * 0.72f, pw * 0.30f, 2.5f * u, item_dim);
    } else if (style_id == "vinyl_stage") {
        // Spinning circular vinyl stage left-center + clock/info right + bottom unlock bar
        const float vx = px + pw * 0.33f;
        const float vy = py + ph * 0.42f;
        const float vr = 16.0f * u;
        canvas.fill_circle(vx, vy, vr + 3.0f * u, nisaba::Paint(acc_soft));
        canvas.fill_circle(vx, vy, vr, nisaba::Paint(nisaba::Color::from_rgba8(18, 20, 26, 240)));
        canvas.stroke_circle(vx, vy, vr * 0.72f, nisaba::Paint(surf_rim), nisaba::Stroke{0.8f * u});
        canvas.fill_circle(vx, vy, vr * 0.36f, nisaba::Paint(acc));
        canvas.fill_circle(vx, vy, 1.8f * u, nisaba::Paint(nisaba::Color::from_rgba8(18, 20, 26, 255)));
        draw_pill(px + pw * 0.58f, py + ph * 0.26f, pw * 0.32f, 8.0f * u, item_col);
        draw_pill(px + pw * 0.58f, py + ph * 0.44f, pw * 0.26f, 3.0f * u, item_dim);
        draw_panel(px + pw * 0.18f, py + ph * 0.76f, pw * 0.64f, 11.0f * u, 5.5f * u);
    } else if (style_id == "split_horizon") {
        // 44/56 architectural split: frosted left with stacked HH/MM + right centered modal
        canvas.fill_rect(*nisaba::Rect::from_xywh(px, py, pw * 0.44f, ph), nisaba::Paint(surf));
        canvas.fill_rect(*nisaba::Rect::from_xywh(px + pw * 0.44f, py, 1.5f * u, ph), nisaba::Paint(acc));
        draw_pill(px + 9.0f * u, py + 15.0f * u, pw * 0.26f, 12.0f * u, item_col);
        draw_pill(px + 9.0f * u, py + 31.0f * u, pw * 0.26f, 12.0f * u, acc);
        draw_pill(px + 9.0f * u, py + 48.0f * u, pw * 0.22f, 2.5f * u, item_dim);
        draw_panel(px + pw * 0.53f, py + ph * 0.24f, pw * 0.39f, ph * 0.52f, 5.5f * u);
        canvas.fill_circle(px + pw * 0.725f, py + ph * 0.41f, 5.0f * u, nisaba::Paint(acc_soft));
        draw_pill(px + pw * 0.59f, py + ph * 0.58f, pw * 0.27f, 4.0f * u, surf_alt);
    } else if (style_id == "orbit_singularity") {
        // Cosmic orbiting top-left clock + concentric center scan portal + sculpted pinched bottom bridge
        canvas.fill_rect(pic_rect, nisaba::Paint(nisaba::Color::from_rgba8(10, 12, 22, 215)));
        // Top-left clock + tiny ring hint
        draw_pill(px + 7.0f * u, py + 8.0f * u, 24.0f * u, 7.0f * u, item_col);
        draw_pill(px + 7.0f * u, py + 17.5f * u, 16.0f * u, 2.2f * u, item_dim);
        // Center concentric orbital rings & scan core
        const float pcx = px + pw * 0.50f;
        const float pcy = py + ph * 0.44f;
        canvas.fill_circle(pcx, pcy, 15.0f * u, nisaba::Paint(acc_soft));
        canvas.stroke_circle(pcx, pcy, 13.5f * u, nisaba::Paint(acc), nisaba::Stroke{1.0f * u});
        canvas.stroke_circle(pcx, pcy, 8.8f * u, nisaba::Paint(surf_rim), nisaba::Stroke{1.0f * u});
        canvas.fill_circle(pcx, pcy, 4.2f * u, nisaba::Paint(acc));
        // Sculpted bottom pinched bridge (left & right rounded wings connected by narrow neck)
        const float by = py + ph - 16.0f * u;
        draw_panel(px + 7.0f * u, by, pw * 0.34f, 11.0f * u, 4.0f * u);
        draw_panel(px + pw - 7.0f * u - pw * 0.34f, by, pw * 0.34f, 11.0f * u, 4.0f * u);
        canvas.fill_rect(*nisaba::Rect::from_xywh(px + 7.0f * u + pw * 0.32f, by + 4.2f * u,
                                                  pw * 0.36f - 14.0f * u, 2.6f * u),
                         nisaba::Paint(acc));
    } else if (style_id == "vault_dial") {
        // Metallic safe combination dial center + left/right telemetry sidebars + top clock
        draw_pill(px + pw * 0.36f, py + 7.0f * u, pw * 0.28f, 5.5f * u, item_col);
        draw_panel(px + 6.0f * u, py + 18.0f * u, pw * 0.23f, ph - 24.0f * u, 4.0f * u);
        draw_panel(px + pw - 6.0f * u - pw * 0.23f, py + 18.0f * u, pw * 0.23f, ph - 24.0f * u, 4.0f * u);
        const float dcx = px + pw * 0.50f;
        const float dcy = py + ph * 0.58f;
        const float dr = 13.5f * u;
        canvas.fill_circle(dcx, dcy, dr, nisaba::Paint(surf));
        canvas.stroke_circle(dcx, dcy, dr, nisaba::Paint(acc), nisaba::Stroke{1.6f * u});
        canvas.stroke_circle(dcx, dcy, dr * 0.68f, nisaba::Paint(surf_rim), nisaba::Stroke{0.9f * u});
        draw_pill(px + pw * 0.41f, py + ph * 0.31f, pw * 0.18f, 4.5f * u, surf_alt);
    } else { // cyber_hud
        // Brutalist tactical HUD with glowing corner brackets & terminal bar
        canvas.fill_rect(pic_rect, nisaba::Paint(nisaba::Color::from_rgba8(10, 13, 18, 220)));
        const float bx = px + 8.0f * u, by = py + 8.0f * u;
        const float bw = pw - 16.0f * u, bh = ph - 16.0f * u;
        const float arm = 8.0f * u;
        nisaba::Paint bp(acc);
        nisaba::Stroke bs{1.4f * u};
        auto draw_corner = [&](float x0, float y0, float dx, float dy) {
            nisaba::PathBuilder pb;
            pb.move_to(x0 + dx, y0);
            pb.line_to(x0, y0);
            pb.line_to(x0, y0 + dy);
            if (auto p = pb.finish()) canvas.stroke_path(*p, bp, bs);
        };
        draw_corner(bx, by, arm, arm);
        draw_corner(bx + bw, by, -arm, arm);
        draw_corner(bx, by + bh, arm, -arm);
        draw_corner(bx + bw, by + bh, -arm, -arm);
        canvas.fill_rect(*nisaba::Rect::from_xywh(px + pw * 0.22f, py + 18.0f * u, pw * 0.56f, 8.0f * u),
                         nisaba::Paint(item_col));
        canvas.fill_rect(*nisaba::Rect::from_xywh(px + pw * 0.20f, py + ph * 0.58f, pw * 0.60f, 11.0f * u),
                         nisaba::Paint(nisaba::Color::from_rgba8(20, 26, 36, 240)));
        canvas.stroke_rect(*nisaba::Rect::from_xywh(px + pw * 0.20f, py + ph * 0.58f, pw * 0.60f, 11.0f * u),
                           nisaba::Paint(acc), nisaba::Stroke{0.9f * u});
        canvas.fill_rect(*nisaba::Rect::from_xywh(px + pw * 0.24f, py + ph * 0.58f + 4.0f * u, 6.0f * u, 3.0f * u),
                         nisaba::Paint(acc));
    }

    canvas.restore();

    if (!selected) {
        canvas.stroke_round_rect(pic_rect, inner_r, inner_r, nisaba::Paint(card_border(pal)), nisaba::Stroke{0.8f});
    }

    const float font_sz = 11.4f * u;
    const float lw = settings::i18n::utf8_text_width(label, font_sz);
    canvas.draw_text(x + (w - lw) * 0.5f, y + h + 17.5f * u, label,
                     nisaba::Paint(selected ? pal.mint : pal.ink), font_sz, "sans");
}

/// Native VAXP Wallpaper Picker Style Preview Tile (108x76 wireframe thumbnail + centered label).
inline void draw_vaxp_wallpaper_tile(nisaba::gpu::GpuCanvas& canvas, float x, float y, float w, float h,
                                     std::string_view style_id, const std::string& label,
                                     bool selected, bool hovered, const Palette& pal, float u) {
    const float outer_r = 12.0f * u;
    const float inner_pad = 3.0f * u;
    const float inner_r = 9.0f * u;
    auto outer_rect = *nisaba::Rect::from_xywh(x, y, w, h);
    auto pic_rect = *nisaba::Rect::from_xywh(x + inner_pad, y + inner_pad,
                                             w - inner_pad * 2.0f, h - inner_pad * 2.0f);

    if (selected) {
        canvas.stroke_round_rect(outer_rect, outer_r, outer_r, nisaba::Paint(pal.mint), nisaba::Stroke{2.5f * u});
    } else if (hovered) {
        canvas.stroke_round_rect(outer_rect, outer_r, outer_r, nisaba::Paint(row_divider(pal)), nisaba::Stroke{1.5f * u});
    }

    canvas.save();
    canvas.clip_rrect(pic_rect, nisaba::BorderRadius::all(inner_r));

    const float px = pic_rect.left();
    const float py = pic_rect.top();
    const float pw = pic_rect.width();
    const float ph = pic_rect.height();
    const bool dark = is_dark(pal);

    if (auto bg_grad = nisaba::LinearGradient::create(
            nisaba::Point{px, py + ph}, nisaba::Point{px + pw, py},
            {
                nisaba::GradientStop::create(0.0f, nisaba::Color::from_rgba8(152, 198, 212, 255)),
                nisaba::GradientStop::create(0.50f, nisaba::Color::from_rgba8(178, 184, 214, 255)),
                nisaba::GradientStop::create(1.0f, nisaba::Color::from_rgba8(224, 186, 174, 255)),
            })) {
        canvas.fill_rect(pic_rect, nisaba::Paint(nisaba::Shader(*bg_grad)));
    } else {
        canvas.fill_rect(pic_rect, nisaba::Paint(nisaba::Color::from_rgba8(172, 184, 206, 255)));
    }
    if (dark) {
        canvas.fill_rect(pic_rect, nisaba::Paint(nisaba::Color::from_rgba8(12, 14, 20, 102)));
    }

    const nisaba::Color surf = dark ? nisaba::Color::from_rgba8(22, 24, 30, 228)
                                    : nisaba::Color::from_rgba8(248, 249, 252, 232);
    const nisaba::Color surf_alt = dark ? nisaba::Color::from_rgba8(42, 46, 56, 235)
                                        : nisaba::Color::from_rgba8(226, 232, 242, 240);
    const nisaba::Color surf_rim = dark ? nisaba::Color::from_rgba8(255, 255, 255, 38)
                                        : nisaba::Color::from_rgba8(0, 0, 0, 26);
    const nisaba::Color thumb_c = dark ? nisaba::Color::from_rgba8(74, 84, 104, 220)
                                       : nisaba::Color::from_rgba8(168, 182, 204, 220);
    const nisaba::Color acc = pal.mint;
    auto acc_soft = acc;
    acc_soft.apply_opacity(0.45f);

    auto draw_box = [&](float rx, float ry, float rw, float rh, float rr, nisaba::Color c) {
        auto r = *nisaba::Rect::from_xywh(rx, ry, rw, rh);
        canvas.fill_round_rect(r, rr, rr, nisaba::Paint(c));
        canvas.stroke_round_rect(r, rr, rr, nisaba::Paint(surf_rim), nisaba::Stroke{0.75f * u});
    };
    auto draw_grid = [&](float gx, float gy, float gw, float gh, int cols, int rows, float gap, float rr, bool acc0) {
        float cw = (gw - gap * static_cast<float>(cols - 1)) / static_cast<float>(cols);
        float ch = (gh - gap * static_cast<float>(rows - 1)) / static_cast<float>(rows);
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < cols; ++c) {
                float ix = gx + static_cast<float>(c) * (cw + gap);
                float iy = gy + static_cast<float>(r) * (ch + gap);
                auto tr = *nisaba::Rect::from_xywh(ix, iy, cw, ch);
                canvas.fill_round_rect(tr, rr, rr, nisaba::Paint((acc0 && r == 0 && c == 0) ? acc_soft : thumb_c));
                if (acc0 && r == 0 && c == 0) {
                    canvas.stroke_round_rect(tr, rr, rr, nisaba::Paint(acc), nisaba::Stroke{0.9f * u});
                }
            }
        }
    };

    if (style_id == "classic_drawer") {
        // Tall centered vertical drawer with active header + 2x4 grid
        const float dw = pw * 0.48f;
        const float dx = px + (pw - dw) * 0.5f;
        draw_box(dx, py + 5.0f * u, dw, ph - 10.0f * u, 5.0f * u, surf);
        draw_box(dx + 4.0f * u, py + 9.0f * u, dw - 8.0f * u, 13.0f * u, 2.5f * u, surf_alt);
        draw_grid(dx + 4.0f * u, py + 26.0f * u, dw - 8.0f * u, ph - 36.0f * u, 2, 4, 2.2f * u, 1.8f * u, true);
    } else if (style_id == "cinema_stage") {
        // Wide studio: large left hero preview + right 2x3 gallery
        draw_box(px + 6.0f * u, py + 8.0f * u, pw - 12.0f * u, ph - 16.0f * u, 5.5f * u, surf);
        draw_box(px + 10.0f * u, py + 12.0f * u, pw * 0.45f, ph - 32.0f * u, 3.5f * u, acc_soft);
        draw_box(px + 10.0f * u, py + ph - 18.0f * u, pw * 0.45f, 6.0f * u, 2.0f * u, surf_alt);
        draw_grid(px + 13.0f * u + pw * 0.45f, py + 12.0f * u, pw * 0.36f, ph - 24.0f * u, 2, 3, 2.2f * u, 1.8f * u, false);
    } else if (style_id == "coverflow_deck") {
        // Fullscreen 3D carousel: dark scrim + fanned overlapping cards + glowing hero + nav dots
        canvas.fill_rect(pic_rect, nisaba::Paint(nisaba::Color::from_rgba8(8, 10, 16, 188)));
        const float cy = py + ph * 0.45f;
        const float mx = px + pw * 0.5f;
        draw_box(mx - 40.0f * u, cy - 9.0f * u, 22.0f * u, 18.0f * u, 2.5f * u, surf_alt);
        draw_box(mx + 18.0f * u, cy - 9.0f * u, 22.0f * u, 18.0f * u, 2.5f * u, surf_alt);
        draw_box(mx - 30.0f * u, cy - 12.0f * u, 26.0f * u, 24.0f * u, 3.0f * u, thumb_c);
        draw_box(mx + 4.0f * u, cy - 12.0f * u, 26.0f * u, 24.0f * u, 3.0f * u, thumb_c);
        auto mid = *nisaba::Rect::from_xywh(mx - 15.0f * u, cy - 15.0f * u, 30.0f * u, 30.0f * u);
        canvas.fill_round_rect(mid, 3.5f * u, 3.5f * u, nisaba::Paint(acc_soft));
        canvas.stroke_round_rect(mid, 3.5f * u, 3.5f * u, nisaba::Paint(acc), nisaba::Stroke{1.3f * u});
        draw_box(mx - 14.0f * u, py + ph - 17.0f * u, 28.0f * u, 3.0f * u, 1.5f * u, surf_alt);
        draw_box(mx - 9.0f * u, py + ph - 11.0f * u, 18.0f * u, 2.2f * u, 1.1f * u, acc_soft);
    } else if (style_id == "hexagons") {
        // Fullscreen honeycomb: dark scrim + staggered hexagon rows
        canvas.fill_rect(pic_rect, nisaba::Paint(nisaba::Color::from_rgba8(8, 10, 16, 188)));
        const float hr = 7.0f * u;
        const float hw = 1.7321f * hr;
        for (int row = 0; row < 3; ++row) {
            const int cols = (row == 1) ? 4 : 3;
            const float row_w = static_cast<float>(cols) * hw;
            const float sx = px + (pw - row_w) * 0.5f + hw * 0.5f;
            const float hy = py + ph * 0.30f + static_cast<float>(row) * hr * 1.5f;
            for (int c = 0; c < cols; ++c) {
                const float hx = sx + static_cast<float>(c) * hw;
                nisaba::PathBuilder hb;
                for (int k = 0; k < 6; ++k) {
                    const float a = 1.5707963f + static_cast<float>(k) * 1.0471976f;
                    const float vx = hx + std::cos(a) * hr * 0.92f;
                    const float vy = hy + std::sin(a) * hr * 0.92f;
                    if (k == 0) hb.move_to(vx, vy); else hb.line_to(vx, vy);
                }
                hb.close();
                const bool hot = (row == 1 && c == 2);
                if (auto hp = hb.finish()) {
                    canvas.fill_path(*hp, nisaba::Paint(hot ? acc_soft : thumb_c));
                    if (hot) canvas.stroke_path(*hp, nisaba::Paint(acc), nisaba::Stroke{1.2f * u});
                }
            }
        }
        draw_box(px + pw * 0.5f - 15.0f * u, py + ph - 11.0f * u, 30.0f * u, 2.6f * u, 1.3f * u, surf_alt);
    } else if (style_id == "bento_atelier") {
        // Asymmetric top 3 Bento tiles + bottom 4x2 widescreen grid
        draw_box(px + 6.0f * u, py + 7.0f * u, pw - 12.0f * u, ph - 14.0f * u, 5.5f * u, surf);
        const float bx = px + 10.0f * u, by = py + 11.0f * u, bw = pw - 20.0f * u;
        draw_box(bx, by, bw * 0.36f, 18.0f * u, 3.0f * u, acc_soft);
        draw_box(bx + bw * 0.39f, by, bw * 0.34f, 18.0f * u, 3.0f * u, surf_alt);
        draw_box(bx + bw * 0.76f, by, bw * 0.24f, 18.0f * u, 3.0f * u, surf_alt);
        draw_grid(bx, by + 21.0f * u, bw, ph - 43.0f * u, 4, 2, 2.2f * u, 2.0f * u, true);
    } else if (style_id == "filmstrip_ribbon") {
        // Wide horizontal panoramic cinema strip
        draw_box(px + 5.0f * u, py + ph * 0.22f, pw - 10.0f * u, ph * 0.56f, 5.0f * u, surf);
        draw_box(px + 9.0f * u, py + ph * 0.22f + 4.0f * u, pw - 18.0f * u, 5.5f * u, 2.5f * u, surf_alt);
        draw_grid(px + 9.0f * u, py + ph * 0.22f + 12.0f * u, pw - 18.0f * u, ph * 0.56f - 17.0f * u,
                  5, 1, 2.0f * u, 2.0f * u, true);
    } else if (style_id == "spotlight_gallery") {
        // Full-width top panoramic editorial banner + 3x2 gallery below
        draw_box(px + 7.0f * u, py + 7.0f * u, pw - 14.0f * u, ph - 14.0f * u, 5.5f * u, surf);
        draw_box(px + 11.0f * u, py + 11.0f * u, pw - 22.0f * u, 18.0f * u, 3.5f * u, acc_soft);
        draw_box(px + 11.0f * u, py + 31.5f * u, pw - 22.0f * u, 5.0f * u, 2.0f * u, surf_alt);
        draw_grid(px + 11.0f * u, py + 39.0f * u, pw - 22.0f * u, ph - 50.0f * u, 3, 2, 2.2f * u, 2.0f * u, false);
    } else if (style_id == "sidebar_studio") {
        // Left pro inspector rail + right spacious 3x3 gallery wall
        draw_box(px + 6.0f * u, py + 8.0f * u, pw - 12.0f * u, ph - 16.0f * u, 5.5f * u, surf);
        draw_box(px + 10.0f * u, py + 12.0f * u, pw * 0.26f, ph - 24.0f * u, 3.0f * u, surf_alt);
        draw_box(px + 12.0f * u, py + 14.0f * u, pw * 0.26f - 4.0f * u, 13.0f * u, 2.0f * u, acc_soft);
        draw_grid(px + 13.0f * u + pw * 0.26f, py + 12.0f * u, pw - 27.0f * u - pw * 0.26f, ph - 24.0f * u,
                  3, 3, 2.0f * u, 1.8f * u, true);
    } else { // minimal_dock
        // Ultra-compact floating bottom capsule dock with 4 widescreen cards
        draw_box(px + 10.0f * u, py + ph * 0.44f, pw - 20.0f * u, ph * 0.44f, 6.0f * u, surf);
        draw_grid(px + 14.0f * u, py + ph * 0.44f + 7.0f * u, pw - 28.0f * u, ph * 0.44f - 12.0f * u,
                  4, 1, 2.2f * u, 2.0f * u, true);
    }

    canvas.restore();

    if (!selected) {
        canvas.stroke_round_rect(pic_rect, inner_r, inner_r, nisaba::Paint(card_border(pal)), nisaba::Stroke{0.8f});
    }

    const float font_sz = 11.4f * u;
    const float lw = settings::i18n::utf8_text_width(label, font_sz);
    canvas.draw_text(x + (w - lw) * 0.5f, y + h + 17.5f * u, label,
                     nisaba::Paint(selected ? pal.mint : pal.ink), font_sz, "sans");
}

/// Crisp Vector Checkmark
inline void draw_checkmark(nisaba::gpu::GpuCanvas& canvas, float cx, float cy, float r,
                           nisaba::Color col, float u) {
    nisaba::Paint p(col);
    nisaba::Stroke st;
    st.width = 1.85f * u;
    st.line_cap = nisaba::LineCap::Round;
    st.line_join = nisaba::LineJoin::Round;
    nisaba::PathBuilder pb;
    pb.move_to(cx - r * 0.65f, cy + r * 0.05f);
    pb.line_to(cx - r * 0.12f, cy + r * 0.55f);
    pb.line_to(cx + r * 0.72f, cy - r * 0.50f);
    if (auto path = pb.finish()) canvas.stroke_path(*path, p, st);
}

/// 1:1 VAXP `AccentSwatch`: vibrant color circle with concentric translucent ring + white check.
inline void draw_vaxp_color_swatch(nisaba::gpu::GpuCanvas& canvas, float cx, float cy,
                                       float dot_r, nisaba::Color col, bool selected, bool hovered,
                                       float u) {
    auto cu8 = col.to_color_u8();
    if (selected || hovered) {
        float ring_r = dot_r + 4.2f * u;
        uint8_t ra = selected ? 115 : 70;
        nisaba::Color ring_col = nisaba::Color::from_rgba8(cu8.r, cu8.g, cu8.b, ra);
        canvas.stroke_circle(cx, cy, ring_r, nisaba::Paint(ring_col), nisaba::Stroke{2.4f * u});
    }
    canvas.fill_circle(cx, cy, dot_r, nisaba::Paint(col));
    if (selected) {
        draw_checkmark(canvas, cx, cy, dot_r * 0.54f, nisaba::Color::WHITE, u);
    }
}

// -----------------------------------------------------------------------------
// Crisp Vector Micro-Glyphs & Illustrations
// -----------------------------------------------------------------------------

inline void draw_chevron_left(nisaba::gpu::GpuCanvas& canvas, float cx, float cy, float r,
                              nisaba::Color col, float u) {
    nisaba::Paint p(col);
    nisaba::Stroke st;
    st.width = 1.45f * u;
    st.line_cap = nisaba::LineCap::Round;
    st.line_join = nisaba::LineJoin::Round;
    nisaba::PathBuilder pb;
    pb.move_to(cx + r * 0.30f, cy - r * 0.60f);
    pb.line_to(cx - r * 0.35f, cy);
    pb.line_to(cx + r * 0.30f, cy + r * 0.60f);
    if (auto path = pb.finish()) canvas.stroke_path(*path, p, st);
}

inline void draw_chevron_right(nisaba::gpu::GpuCanvas& canvas, float cx, float cy, float r,
                               nisaba::Color col, float u) {
    nisaba::Paint p(col);
    nisaba::Stroke st;
    st.width = 1.45f * u;
    st.line_cap = nisaba::LineCap::Round;
    st.line_join = nisaba::LineJoin::Round;
    nisaba::PathBuilder pb;
    pb.move_to(cx - r * 0.30f, cy - r * 0.60f);
    pb.line_to(cx + r * 0.35f, cy);
    pb.line_to(cx - r * 0.30f, cy + r * 0.60f);
    if (auto path = pb.finish()) canvas.stroke_path(*path, p, st);
}

inline void draw_chevron_down(nisaba::gpu::GpuCanvas& canvas, float cx, float cy, float r,
                              nisaba::Color col, float u) {
    nisaba::Paint p(col);
    nisaba::Stroke st;
    st.width = 1.45f * u;
    st.line_cap = nisaba::LineCap::Round;
    st.line_join = nisaba::LineJoin::Round;
    nisaba::PathBuilder pb;
    pb.move_to(cx - r * 0.60f, cy - r * 0.25f);
    pb.line_to(cx, cy + r * 0.35f);
    pb.line_to(cx + r * 0.60f, cy - r * 0.25f);
    if (auto path = pb.finish()) canvas.stroke_path(*path, p, st);
}

/// Compact up/down chevrons for VAXP RowComboBox dropdown triggers.
inline void draw_chevron_up_down(nisaba::gpu::GpuCanvas& canvas, float cx, float cy, float r,
                                 nisaba::Color col, float u) {
    nisaba::Paint p(col);
    nisaba::Stroke st;
    st.width = 1.35f * u;
    st.line_cap = nisaba::LineCap::Round;
    st.line_join = nisaba::LineJoin::Round;

    nisaba::PathBuilder pb_up;
    pb_up.move_to(cx - r * 0.48f, cy - r * 0.22f);
    pb_up.line_to(cx, cy - r * 0.68f);
    pb_up.line_to(cx + r * 0.48f, cy - r * 0.22f);
    if (auto path = pb_up.finish()) canvas.stroke_path(*path, p, st);

    nisaba::PathBuilder pb_dn;
    pb_dn.move_to(cx - r * 0.48f, cy + r * 0.22f);
    pb_dn.line_to(cx, cy + r * 0.68f);
    pb_dn.line_to(cx + r * 0.48f, cy + r * 0.22f);
    if (auto path = pb_dn.finish()) canvas.stroke_path(*path, p, st);
}

/// VAXP `RowComboBox` inside a 44px ListRow (auto-mirrored in RTL).
inline nisaba::Rect draw_inline_dropdown_row(nisaba::gpu::GpuCanvas& canvas,
                                             float card_x, float card_w, float ry, float row_h,
                                             const std::string& label, const std::string& value_text,
                                             bool open, float mouse_x, float mouse_y,
                                             const Palette& pal, float u, bool divider = true) {
    const bool rtl = settings::i18n::is_rtl();
    float ty = ry + row_h * 0.5f + 4.5f * u;
    const float lbl_sz = 13.0f * u;
    if (rtl) {
        float lw = settings::i18n::utf8_text_width(label, lbl_sz);
        canvas.draw_text(card_x + card_w - 16.0f * u - lw, ty, label, nisaba::Paint(pal.ink), lbl_sz, "sans");
    } else {
        canvas.draw_text(card_x + 16.0f * u, ty, label, nisaba::Paint(pal.ink), lbl_sz, "sans");
    }

    float est_text_w = settings::i18n::utf8_text_width(value_text, 12.5f * u);
    float trig_w = std::clamp(est_text_w + 42.0f * u, 112.0f * u, std::max(140.0f * u, card_w * 0.48f));
    float trig_h = 30.0f * u;
    float trig_x = rtl ? (card_x + 16.0f * u) : (card_x + card_w - 16.0f * u - trig_w);
    float trig_y = ry + (row_h - trig_h) * 0.5f;
    auto trig_r = *nisaba::Rect::from_xywh(trig_x, trig_y, trig_w, trig_h);

    bool hov = (mouse_x >= trig_r.left() && mouse_x <= trig_r.right() &&
                mouse_y >= trig_r.top() && mouse_y <= trig_r.bottom());

    float rad = 8.0f * u;
    nisaba::Color bg = button_fill(pal, hov || open);
    canvas.fill_round_rect(trig_r, rad, rad, nisaba::Paint(bg));

    if (open) {
        canvas.stroke_round_rect(trig_r, rad, rad, nisaba::Paint(pal.mint), nisaba::Stroke{1.25f});
    } else if (hov) {
        canvas.stroke_round_rect(trig_r, rad, rad, nisaba::Paint(button_border(pal)), nisaba::Stroke{1.0f});
    }

    // Current value label inside trigger
    canvas.save();
    if (rtl) {
        canvas.clip_rect(*nisaba::Rect::from_xywh(trig_x + 22.0f * u, trig_y, std::max(10.0f * u, trig_w - 30.0f * u), trig_h));
        float vw = settings::i18n::utf8_text_width(value_text, 12.5f * u);
        canvas.draw_text(std::max(trig_x + 24.0f * u, trig_r.right() - 12.0f * u - vw),
                         trig_y + trig_h * 0.5f + 4.2f * u,
                         value_text, nisaba::Paint(pal.ink), 12.5f * u, "sans");
    } else {
        canvas.clip_rect(*nisaba::Rect::from_xywh(trig_x + 10.0f * u, trig_y, std::max(10.0f * u, trig_w - 30.0f * u), trig_h));
        canvas.draw_text(trig_x + 12.0f * u, trig_y + trig_h * 0.5f + 4.2f * u,
                         value_text, nisaba::Paint(pal.ink), 12.5f * u, "sans");
    }
    canvas.restore();

    // Up/down selector chevrons
    draw_chevron_up_down(canvas, rtl ? (trig_r.left() + 13.0f * u) : (trig_r.right() - 13.0f * u),
                         trig_y + trig_h * 0.5f,
                         5.0f * u, open ? pal.mint : pal.faint, u);

    if (divider) draw_row_divider(canvas, card_x, card_w, ry + row_h, pal, u);
    return trig_r;
}

/// VAXP floating dropdown popup menu (`menu.cpp`: 28px rows, 5px inset, 240px max height,
/// MenuHighlight accent hover with white ink, checkmark column, auto-flip & scroll indicator).
inline nisaba::Rect draw_dropdown_menu(nisaba::gpu::GpuCanvas& canvas,
                                       const nisaba::Rect& trigger_rect,
                                       const nisaba::Rect& bounds_rect,
                                       const std::vector<std::string>& items,
                                       int selected_index,
                                       float& scroll_y,
                                       float& out_max_scroll,
                                       std::vector<std::pair<nisaba::Rect, int>>& out_item_rects,
                                       float mouse_x, float mouse_y,
                                       const Palette& pal, float u) {
    out_item_rects.clear();
    out_max_scroll = 0.0f;
    if (items.empty()) return {};

    const bool rtl = settings::i18n::is_rtl();
    const bool dark = is_dark(pal);
    const float margin = 5.0f * u;
    const float item_h = 28.0f * u;
    const float max_menu_h = 240.0f * u;

    // Measure widest item label
    float max_label_w = 0.0f;
    for (const auto& s : items) {
        max_label_w = std::max(max_label_w, settings::i18n::utf8_text_width(s, 12.5f * u));
    }
    const float content_h = static_cast<float>(items.size()) * item_h;
    const float menu_h = std::min(max_menu_h, content_h + margin * 2.0f);
    const bool scrollable = (content_h + margin * 2.0f > max_menu_h + 0.5f);
    const float trail_scroll = scrollable ? 10.0f * u : 0.0f;

    const float menu_w = std::clamp(std::max(trigger_rect.width(), max_label_w + 46.0f * u + trail_scroll),
                                    158.0f * u, std::max(180.0f * u, bounds_rect.width() - 24.0f * u));

    // Align with trigger edge (left in RTL, right in LTR), clamped inside bounds_rect
    float mx = rtl ? trigger_rect.left() : (trigger_rect.right() - menu_w);
    mx = std::clamp(mx, bounds_rect.left() + 8.0f * u, std::max(bounds_rect.left() + 8.0f * u, bounds_rect.right() - menu_w - 8.0f * u));

    // Open below trigger unless it overflows the bottom and fits better above
    float gap = 4.0f * u;
    float space_below = bounds_rect.bottom() - (trigger_rect.bottom() + gap) - 8.0f * u;
    float space_above = (trigger_rect.top() - gap) - bounds_rect.top() - 8.0f * u;
    float my = trigger_rect.bottom() + gap;
    if (menu_h > space_below && space_above > space_below) {
        my = std::max(bounds_rect.top() + 8.0f * u, trigger_rect.top() - gap - menu_h);
    } else if (my + menu_h > bounds_rect.bottom() - 8.0f * u) {
        my = std::max(bounds_rect.top() + 8.0f * u, bounds_rect.bottom() - 8.0f * u - menu_h);
    }

    auto menu_r = *nisaba::Rect::from_xywh(mx, my, menu_w, menu_h);
    const float rad = 12.0f * u;

    // Soft ambient elevation shadow
    nisaba::effects::DropShadow sh(0.0f, 6.0f * u, 18.0f * u,
                                   nisaba::Color::from_rgba8(0, 0, 0, dark ? 110 : 46));
    canvas.draw_round_rect_shadow(menu_r, rad, rad, sh);

    // Opaque elevated VAXP popup surface
    nisaba::Color surf = dark
        ? nisaba::Color::from_rgba8(44, 44, 46, 250)
        : nisaba::Color::from_rgba8(255, 255, 255, 252);
    canvas.fill_round_rect(menu_r, rad, rad, nisaba::Paint(surf));

    nisaba::Color rim = dark
        ? nisaba::Color::from_rgba8(255, 255, 255, 28)
        : nisaba::Color::from_rgba8(0, 0, 0, 22);
    canvas.stroke_round_rect(menu_r, rad, rad, nisaba::Paint(rim), nisaba::Stroke{1.0f});

    const float view_h = std::max(1.0f, menu_h - margin * 2.0f);
    out_max_scroll = std::max(0.0f, content_h - view_h);
    scroll_y = std::clamp(scroll_y, 0.0f, out_max_scroll);

    auto inner_clip = *nisaba::Rect::from_xywh(mx + margin, my + margin,
                                               std::max(1.0f, menu_w - margin * 2.0f), view_h);
    canvas.save();
    canvas.clip_rect(inner_clip);

    const auto mu8 = pal.mint.to_color_u8();
    const nisaba::Color hl_col = nisaba::Color::from_rgba8(mu8.r, mu8.g, mu8.b, dark ? 210 : 230);
    const float row_w = std::max(1.0f, menu_w - margin * 2.0f - trail_scroll);

    for (size_t i = 0; i < items.size(); ++i) {
        float iy = my + margin + static_cast<float>(i) * item_h - scroll_y;
        if (iy + item_h < inner_clip.top() || iy > inner_clip.bottom()) continue;

        auto ir = *nisaba::Rect::from_xywh(mx + margin, iy, row_w, item_h);
        // Clamp hit rect to visible clip so clicking outside clipped area never hits hidden rows
        float hit_top = std::max(ir.top(), inner_clip.top());
        float hit_bot = std::min(ir.bottom(), inner_clip.bottom());
        if (hit_bot > hit_top) {
            auto hit_r = *nisaba::Rect::from_xywh(ir.left(), hit_top, ir.width(), hit_bot - hit_top);
            out_item_rects.push_back({hit_r, static_cast<int>(i)});

            bool hov = (mouse_x >= hit_r.left() && mouse_x <= hit_r.right() &&
                        mouse_y >= hit_r.top() && mouse_y <= hit_r.bottom());
            bool sel = (static_cast<int>(i) == selected_index);

            if (hov) {
                canvas.fill_round_rect(ir, 7.0f * u, 7.0f * u, nisaba::Paint(hl_col));
            }

            nisaba::Color fg = hov ? nisaba::Color::WHITE : pal.ink;
            if (rtl) {
                if (sel) {
                    draw_checkmark(canvas, ir.right() - 13.0f * u, iy + item_h * 0.5f, 4.6f * u,
                                   hov ? nisaba::Color::WHITE : pal.mint, u);
                }
                float iw = settings::i18n::utf8_text_width(items[i], 12.5f * u);
                canvas.draw_text(std::max(ir.left() + 8.0f * u, ir.right() - 27.0f * u - iw),
                                 iy + item_h * 0.5f + 4.2f * u,
                                 items[i], nisaba::Paint(fg), 12.5f * u, "sans");
            } else {
                if (sel) {
                    draw_checkmark(canvas, ir.left() + 13.0f * u, iy + item_h * 0.5f, 4.6f * u,
                                   hov ? nisaba::Color::WHITE : pal.mint, u);
                }
                canvas.draw_text(ir.left() + 27.0f * u, iy + item_h * 0.5f + 4.2f * u,
                                 items[i], nisaba::Paint(fg), 12.5f * u, "sans");
            }
        }
    }

    // Thin 3px VAXP menu scroll indicator
    if (out_max_scroll > 0.5f) {
        float ind_h = std::max(24.0f * u, view_h * (view_h / content_h));
        float ind_y = inner_clip.top() + (view_h - ind_h) * (scroll_y / out_max_scroll);
        nisaba::Color ind_col = dark
            ? nisaba::Color::from_rgba8(255, 255, 255, 92)
            : nisaba::Color::from_rgba8(0, 0, 0, 76);
        canvas.fill_round_rect(*nisaba::Rect::from_xywh(mx + menu_w - margin - 4.0f * u, ind_y, 3.0f * u, ind_h),
                               1.5f * u, 1.5f * u, nisaba::Paint(ind_col));
    }

    canvas.restore();
    return menu_r;
}

inline void draw_info_circle(nisaba::gpu::GpuCanvas& canvas, float cx, float cy, float r,
                             nisaba::Color col, float u) {
    nisaba::Paint p(col);
    canvas.stroke_circle(cx, cy, r, p, nisaba::Stroke{1.15f * u});
    canvas.fill_circle(cx, cy - r * 0.38f, std::max(0.9f, r * 0.14f), p);
    canvas.stroke_line(cx, cy - r * 0.08f, cx, cy + r * 0.45f, p, nisaba::Stroke{1.2f * u});
}

inline void draw_sun(nisaba::gpu::GpuCanvas& canvas, float cx, float cy, float r,
                     nisaba::Color col, float u) {
    nisaba::Paint p(col);
    canvas.fill_circle(cx, cy, r * 0.44f, p);
    nisaba::Stroke st{1.2f * u};
    st.line_cap = nisaba::LineCap::Round;
    for (int i = 0; i < 8; ++i) {
        float a = static_cast<float>(i) * 0.78539816f;
        float ca = std::cos(a), sa = std::sin(a);
        canvas.stroke_line(cx + ca * r * 0.64f, cy + sa * r * 0.64f,
                           cx + ca * r * 0.96f, cy + sa * r * 0.96f, p, st);
    }
}

/// Stylized Display Illustration (clean VAXP style for Display & About pages).
inline void draw_mac_display_illustration(nisaba::gpu::GpuCanvas& canvas,
                                          float cx, float cy, float w, float h,
                                          bool selected, const Palette& pal, float u) {
    float screen_h = h * 0.78f;
    float bezel_x = cx - w * 0.5f;
    float bezel_y = cy - h * 0.5f;
    auto bezel = *nisaba::Rect::from_xywh(bezel_x, bezel_y, w, screen_h);

    canvas.fill_round_rect(bezel, 8.0f * u, 8.0f * u, nisaba::Paint(nisaba::Color::from_rgba8(28, 28, 32, 255)));

    auto scr = *nisaba::Rect::from_xywh(bezel_x + 3.5f * u, bezel_y + 3.5f * u, w - 7.0f * u, screen_h - 7.0f * u);
    if (auto grad = nisaba::LinearGradient::create(
            nisaba::Point{scr.left(), scr.top()}, nisaba::Point{scr.right(), scr.bottom()},
            {
                nisaba::GradientStop::create(0.0f, nisaba::Color::from_rgba8(51, 133, 255, 255)),
                nisaba::GradientStop::create(0.55f, nisaba::Color::from_rgba8(3, 180, 203, 255)),
                nisaba::GradientStop::create(1.0f, nisaba::Color::from_rgba8(133, 133, 252, 255)),
            })) {
        canvas.fill_round_rect(scr, 5.0f * u, 5.0f * u, nisaba::Paint(nisaba::Shader(*grad)));
    } else {
        canvas.fill_round_rect(scr, 5.0f * u, 5.0f * u, nisaba::Paint(pal.mint));
    }

    canvas.fill_round_rect(*nisaba::Rect::from_xywh(scr.left(), scr.top(), scr.width(), 5.0f * u),
                           2.5f * u, 2.5f * u, nisaba::Paint(nisaba::Color::from_rgba8(255, 255, 255, 86)));
    float dock_w = scr.width() * 0.52f;
    canvas.fill_round_rect(*nisaba::Rect::from_xywh(cx - dock_w * 0.5f, scr.bottom() - 7.0f * u, dock_w, 4.5f * u),
                           2.2f * u, 2.2f * u, nisaba::Paint(nisaba::Color::from_rgba8(255, 255, 255, 130)));

    float neck_w = w * 0.18f;
    float neck_h = h * 0.16f;
    float base_w = w * 0.42f;
    float base_h = std::max(2.5f * u, h * 0.055f);
    nisaba::Color alu = is_dark(pal)
        ? nisaba::Color::from_rgba8(120, 122, 128, 255)
        : nisaba::Color::from_rgba8(186, 188, 196, 255);
    canvas.fill_rect(*nisaba::Rect::from_xywh(cx - neck_w * 0.5f, bezel_y + screen_h, neck_w, neck_h), nisaba::Paint(alu));
    canvas.fill_round_rect(*nisaba::Rect::from_xywh(cx - base_w * 0.5f, bezel_y + screen_h + neck_h - 1.0f * u, base_w, base_h),
                           1.5f * u, 1.5f * u, nisaba::Paint(alu));

    if (selected) {
        auto ring = *nisaba::Rect::from_xywh(bezel_x - 3.0f * u, bezel_y - 3.0f * u, w + 6.0f * u, screen_h + 6.0f * u);
        canvas.stroke_round_rect(ring, 11.0f * u, 11.0f * u, nisaba::Paint(pal.mint), nisaba::Stroke{2.0f * u});
    }
}

/// VAXP Slim Floating Scrollbar (`scroll_bar.cpp`).
inline void draw_scrollbar(nisaba::gpu::GpuCanvas& canvas, const nisaba::Rect& content_rect,
                           float scroll_y, float max_scroll, float total_h,
                           const Palette& pal, float u) {
    if (max_scroll <= 1.0f) return;
    float visible_h = content_rect.height();
    float track_h = std::max(40.0f * u, visible_h - 16.0f * u);
    float ratio = std::clamp(visible_h / std::max(visible_h, total_h), 0.08f, 1.0f);
    float thumb_h = std::max(32.0f * u, track_h * ratio);
    float thumb_y = content_rect.top() + 8.0f * u + (track_h - thumb_h) * std::clamp(scroll_y / max_scroll, 0.0f, 1.0f);
    float sx = content_rect.right() - 8.0f * u;
    nisaba::Color col = is_dark(pal)
        ? nisaba::Color::from_rgba8(255, 255, 255, 96)
        : nisaba::Color::from_rgba8(0, 0, 0, 82);
    canvas.fill_round_rect(*nisaba::Rect::from_xywh(sx, thumb_y, 5.0f * u, thumb_h),
                           2.5f * u, 2.5f * u, nisaba::Paint(col));
}

// -----------------------------------------------------------------------------
// VAXP NavigationItem, RadioButton, CheckBox, and TextField Helpers
// -----------------------------------------------------------------------------

/// VAXP `NavigationItem` row (44px, auto-mirrored in RTL).
inline nisaba::Rect draw_navigation_row(nisaba::gpu::GpuCanvas& canvas,
                                        float card_x, float card_w, float ry, float row_h,
                                        const std::string& label, const std::string& value_text,
                                        bool has_leading_icon, float mouse_x, float mouse_y,
                                        const Palette& pal, float u, bool divider = true) {
    const bool rtl = settings::i18n::is_rtl();
    auto row_r = *nisaba::Rect::from_xywh(card_x, ry, card_w, row_h);
    bool hov = (mouse_x >= row_r.left() && mouse_x <= row_r.right() &&
                mouse_y >= row_r.top() && mouse_y <= row_r.bottom());
    if (hov) {
        auto hr = *nisaba::Rect::from_xywh(card_x + 4.0f * u, ry + 2.0f * u, card_w - 8.0f * u, row_h - 4.0f * u);
        canvas.fill_round_rect(hr, 10.0f * u, 10.0f * u, nisaba::Paint(hover_fill(pal)));
    }

    float ty = ry + row_h * 0.5f + 4.5f * u;
    const float lbl_sz = 13.0f * u;
    if (rtl) {
        float lw = settings::i18n::utf8_text_width(label, lbl_sz);
        float text_r = card_x + card_w - (has_leading_icon ? 50.0f * u : 16.0f * u);
        canvas.draw_text(text_r - lw, ty, label, nisaba::Paint(pal.ink), lbl_sz, "sans");
        if (!value_text.empty()) {
            canvas.draw_text(card_x + 34.0f * u, ty, value_text, nisaba::Paint(pal.faint), 12.2f * u, "sans");
        }
        draw_chevron_left(canvas, card_x + 20.0f * u, ry + row_h * 0.5f, 4.8f * u, pal.faint, u);
    } else {
        float text_x = card_x + (has_leading_icon ? 50.0f * u : 16.0f * u);
        canvas.draw_text(text_x, ty, label, nisaba::Paint(pal.ink), lbl_sz, "sans");
        if (!value_text.empty()) {
            float vw = settings::i18n::utf8_text_width(value_text, 12.2f * u);
            canvas.draw_text(card_x + card_w - 34.0f * u - vw, ty, value_text,
                             nisaba::Paint(pal.faint), 12.2f * u, "sans");
        }
        draw_chevron_right(canvas, card_x + card_w - 20.0f * u, ry + row_h * 0.5f, 4.8f * u, pal.faint, u);
    }

    if (divider) {
        draw_row_divider(canvas, card_x, card_w, ry + row_h, pal, u, has_leading_icon ? 50.0f : 16.0f);
    }
    return row_r;
}

/// VAXP RadioButton row (44px, auto-mirrored in RTL) with animated SpringController selection dot.
inline nisaba::Rect draw_radio_row(nisaba::gpu::GpuCanvas& canvas,
                                   float card_x, float card_w, float ry, float row_h,
                                   const std::string& label, bool checked,
                                   float mouse_x, float mouse_y,
                                   const Palette& pal, float u,
                                   std::string_view anim_key, bool divider = true) {
    const bool rtl = settings::i18n::is_rtl();
    auto row_r = *nisaba::Rect::from_xywh(card_x, ry, card_w, row_h);
    bool hov = (mouse_x >= row_r.left() && mouse_x <= row_r.right() &&
                mouse_y >= row_r.top() && mouse_y <= row_r.bottom());
    if (hov) {
        auto hr = *nisaba::Rect::from_xywh(card_x + 4.0f * u, ry + 2.0f * u, card_w - 8.0f * u, row_h - 4.0f * u);
        canvas.fill_round_rect(hr, 10.0f * u, 10.0f * u, nisaba::Paint(hover_fill(pal)));
    }

    float t = checked ? 1.0f : 0.0f;
    if (!anim_key.empty()) {
        t = std::clamp(SpringPool::instance().sample(anim_key, t, vaxp_switch_spring()).value(), 0.0f, 1.0f);
    }

    float rcx = rtl ? (card_x + card_w - 25.0f * u) : (card_x + 25.0f * u);
    float rcy = ry + row_h * 0.5f;
    float rad = 9.0f * u;
    nisaba::Color ring_col = mix_color(pal.switch_off, pal.mint, t);
    if (t > 0.05f) {
        canvas.fill_circle(rcx, rcy, rad, nisaba::Paint(ring_col));
        canvas.fill_circle(rcx, rcy, 3.6f * u * t, nisaba::Paint(nisaba::Color::WHITE));
    } else {
        canvas.stroke_circle(rcx, rcy, rad - 0.8f * u, nisaba::Paint(ring_col), nisaba::Stroke{1.6f * u});
    }

    const float lbl_sz = 13.0f * u;
    if (rtl) {
        float lw = settings::i18n::utf8_text_width(label, lbl_sz);
        canvas.draw_text(card_x + card_w - 44.0f * u - lw, ry + row_h * 0.5f + 4.5f * u, label,
                         nisaba::Paint(pal.ink), lbl_sz, "sans");
    } else {
        canvas.draw_text(card_x + 44.0f * u, ry + row_h * 0.5f + 4.5f * u, label,
                         nisaba::Paint(pal.ink), lbl_sz, "sans");
    }

    if (divider) draw_row_divider(canvas, card_x, card_w, ry + row_h, pal, u, 44.0f);
    return row_r;
}

/// VAXP CheckBox inline control (`18x18` rounded square + label, auto-mirrored in RTL).
inline nisaba::Rect draw_checkbox_inline(nisaba::gpu::GpuCanvas& canvas,
                                         float x, float cy, float max_w,
                                         const std::string& label, bool checked,
                                         const Palette& pal, float u,
                                         std::string_view anim_key = {}) {
    const bool rtl = settings::i18n::is_rtl();
    float sz = 18.0f * u;
    float bx = rtl ? (x + max_w - sz) : x;
    auto box = *nisaba::Rect::from_xywh(bx, cy - sz * 0.5f, sz, sz);

    float t = checked ? 1.0f : 0.0f;
    if (!anim_key.empty()) {
        t = std::clamp(SpringPool::instance().sample(anim_key, t, vaxp_switch_spring()).value(), 0.0f, 1.0f);
    }

    if (t > 0.05f) {
        canvas.fill_round_rect(box, 5.0f * u, 5.0f * u, nisaba::Paint(mix_color(pal.switch_off, pal.mint, t)));
        draw_checkmark(canvas, bx + sz * 0.5f, cy, 4.5f * u, nisaba::Color::WHITE, u);
    } else {
        canvas.fill_round_rect(box, 5.0f * u, 5.0f * u, nisaba::Paint(recessed_fill(pal)));
        canvas.stroke_round_rect(box, 5.0f * u, 5.0f * u, nisaba::Paint(button_border(pal)), nisaba::Stroke{1.2f});
    }

    const float font_sz = 12.6f * u;
    if (rtl) {
        float lw = settings::i18n::utf8_text_width(label, font_sz);
        canvas.draw_text(std::max(x, bx - 10.0f * u - lw), cy + 4.5f * u, label, nisaba::Paint(pal.ink), font_sz, "sans");
    } else {
        canvas.draw_text(x + sz + 10.0f * u, cy + 4.5f * u, label, nisaba::Paint(pal.ink), font_sz, "sans");
    }
    return *nisaba::Rect::from_xywh(x, cy - 14.0f * u, max_w, 28.0f * u);
}

/// VAXP TextField (`32px` height, `8px` radius, blue focus border + blinking caret, auto-mirrored in RTL).
inline void draw_text_field(nisaba::gpu::GpuCanvas& canvas, const nisaba::Rect& rect,
                            const std::string& value, const std::string& placeholder,
                            bool focused, bool enabled, float caret_phase,
                            const Palette& pal, float u) {
    const bool rtl = settings::i18n::is_rtl();
    float rad = 8.0f * u;
    nisaba::Color bg = enabled
        ? detail::apply_surface_opacity(is_dark(pal) ? pal.win_bg : pal.glass_card_hover,
                                        std::clamp(pal.surface_opacity, 0.25f, 1.0f))
        : recessed_fill(pal);
    canvas.fill_round_rect(rect, rad, rad, nisaba::Paint(bg));

    if (focused && enabled) {
        canvas.stroke_round_rect(rect, rad, rad, nisaba::Paint(pal.mint), nisaba::Stroke{1.4f});
    } else {
        canvas.stroke_round_rect(rect, rad, rad, nisaba::Paint(button_border(pal)), nisaba::Stroke{1.0f});
    }

    canvas.save();
    auto inner = *nisaba::Rect::from_xywh(rect.left() + 8.0f * u, rect.top(),
                                          std::max(8.0f * u, rect.width() - 16.0f * u), rect.height());
    canvas.clip_rect(inner);

    float ty = rect.top() + rect.height() * 0.5f + 4.3f * u;
    float tx = rect.left() + 10.0f * u;
    if (value.empty()) {
        float ph_sz = 12.4f * u;
        float ph_x = rtl
            ? std::max(tx, rect.right() - 10.0f * u - settings::i18n::utf8_text_width(placeholder, ph_sz))
            : tx;
        canvas.draw_text(ph_x, ty, placeholder, nisaba::Paint(pal.muted), ph_sz, "sans");
    } else {
        float v_sz = 12.5f * u;
        float vw = settings::i18n::utf8_text_width(value, v_sz);
        float vx = rtl
            ? std::max(tx, rect.right() - 10.0f * u - vw)
            : tx;
        canvas.draw_text(vx, ty, value, nisaba::Paint(enabled ? pal.ink : pal.muted), v_sz, "sans");
    }

    if (focused && enabled && caret_phase < 0.55f) {
        float cw = settings::i18n::utf8_text_width(value, 12.5f * u);
        float cx = rtl
            ? std::max(rect.left() + 10.0f * u, rect.right() - 10.0f * u - cw - 1.0f * u)
            : std::min(rect.right() - 10.0f * u, tx + cw + 1.0f * u);
        canvas.stroke_line(cx, rect.top() + 7.0f * u, cx, rect.bottom() - 7.0f * u,
                           nisaba::Paint(pal.mint), nisaba::Stroke{1.4f * u});
    }
    canvas.restore();
}

/// Crisp 12-spoke radial activity indicator (VAXP progressive spoke fade).
/// `phase` is a continuously advancing value in [0, 1) representing one full clockwise turn.
inline void draw_activity_spinner(nisaba::gpu::GpuCanvas& canvas, float cx, float cy,
                                  float radius, float phase, nisaba::Color col, float u) {
    constexpr int kSpokes = 12;
    const auto c8 = col.to_color_u8();
    const float r_in = radius * 0.48f;
    const float r_out = radius;
    const int head = static_cast<int>(std::floor(std::fmod(std::max(0.0f, phase), 1.0f) * kSpokes)) % kSpokes;

    nisaba::Stroke st;
    st.width = std::max(1.35f, radius * 0.22f);
    st.line_cap = nisaba::LineCap::Round;
    (void)u;

    for (int i = 0; i < kSpokes; ++i) {
        // Steps behind the leading spoke (0 = brightest, 11 = faintest tail)
        int dist = (head - i + kSpokes) % kSpokes;
        float t = 1.0f - static_cast<float>(dist) / static_cast<float>(kSpokes);
        float alpha_f = 0.14f + 0.86f * (t * t);
        uint8_t a8 = static_cast<uint8_t>(std::lround(static_cast<float>(c8.a) * alpha_f));

        float ang = (static_cast<float>(i) / static_cast<float>(kSpokes)) * 2.0f * std::numbers::pi_v<float>
                    - std::numbers::pi_v<float> * 0.5f;
        float ca = std::cos(ang);
        float sa = std::sin(ang);
        canvas.stroke_line(cx + ca * r_in, cy + sa * r_in,
                           cx + ca * r_out, cy + sa * r_out,
                           nisaba::Paint(nisaba::Color::from_rgba8(c8.r, c8.g, c8.b, a8)), st);
    }
}

} // namespace settings::vaxp
