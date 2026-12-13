#include "settings/views/power_view.hpp"
#include "settings/i18n.hpp"
#include "settings/vaxp_ui.hpp"
#include "settings/services/config_service.hpp"
#include "settings/vector_icons.hpp"
#include "nisaba/canvas/paint.hpp"
#include <algorithm>
#include <cstdio>

namespace settings {

PowerView::PowerView() = default;

void PowerView::update(float dt) {
    // Smooth scroll interpolation
    scroll_y_ += (target_scroll_y_ - scroll_y_) * std::min(1.0f, dt * 15.0f);

    if (status_feedback_timer_ > 0.0f) {
        status_feedback_timer_ -= dt;
        if (status_feedback_timer_ <= 0.0f) {
            action_status_feedback_.clear();
        }
    }
}

std::string PowerView::get_status_badge() const {
    return services::PowerService::instance().get_status_badge();
}

bool PowerView::handle_scroll(float /*x*/, float /*y*/, float dy) {
    target_scroll_y_ = std::clamp(target_scroll_y_ - dy * 45.0f, 0.0f, max_scroll_y_);
    return true;
}

void PowerView::render(nisaba::gpu::GpuCanvas& canvas, const nisaba::Rect& content_rect, const Palette& pal, const UnitScale& scale) {
    rects_profiles_.clear();
    rects_actions_.clear();
    rects_dim_timeouts_.clear();
    rects_dim_percents_.clear();
    rects_lock_timeouts_.clear();
    rects_suspend_timeouts_.clear();
    rect_idle_enabled_tog_ = nisaba::Rect{};
    rect_caffeine_tog_ = nisaba::Rect{};
    rect_lock_before_sleep_tog_ = nisaba::Rect{};
    rect_confirm_btn_ = nisaba::Rect{};
    rect_cancel_btn_ = nisaba::Rect{};

    auto& pwr = services::PowerService::instance();
    auto telem = pwr.get_battery_telemetry();
    auto profiles = pwr.get_available_profiles();
    std::string active_prof = pwr.get_active_profile_id();
    auto shell_cfg = services::ConfigService::instance().get();

    const float u = scale.u;
    const bool rtl = i18n::is_rtl();
    auto col = vaxp::compute_column(content_rect, u);
    const float cx = col.x;
    const float avail_w = col.w;
    const float start_y = content_rect.top() + 12.0f * u - scroll_y_;
    float cy = start_y;

    nisaba::Paint title_p(pal.ink);
    nisaba::Paint sub_p(pal.faint);
    const float ix = cx + 16.0f * u;
    const float iw = avail_w - 32.0f * u;
    const float tog_w = 38.0f * u;
    const float tog_h = 20.0f * u;

    // -------------------------------------------------------------
    // 1. VAXP Battery Level Graph + Health Card
    // -------------------------------------------------------------
    {
        const float graph_h = 144.0f * u;
        const float health_h = 44.0f * u;
        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, graph_h + health_h), pal, u);

        float pct = static_cast<float>(std::clamp(telem.percentage, 0.0, 100.0));
        nisaba::Color fill_col = pal.success; // #2EC347
        if (pct <= 15.0f) fill_col = pal.alert;
        else if (pct <= 30.0f) fill_col = nisaba::Color::from_rgba8(0xFE, 0xA0, 0x42, 255);

        char pct_str[64];
        snprintf(pct_str, sizeof(pct_str), "%.0f%%", telem.percentage);
        std::string state_lbl = pwr.get_state_label();
        std::string power_source_str = state_lbl + "  •  " + i18n::tr(telem.on_ac ? "power.ac_power" : "power.on_battery");
        if (!telem.on_ac && telem.time_to_empty > 0) {
            int hrs = static_cast<int>(telem.time_to_empty / 3600);
            int mins = static_cast<int>((telem.time_to_empty % 3600) / 60);
            char rem_buf[64];
            snprintf(rem_buf, sizeof(rem_buf), " (%dh %02dm)", hrs, mins);
            power_source_str += rem_buf;
        }

        const std::string bat_lbl = i18n::tr("power.battery_level");
        const float bat_lbl_w = i18n::utf8_text_width(bat_lbl, 13.0f * u);
        const float pct_w = i18n::utf8_text_width(pct_str, 13.5f * u);
        const float src_w = i18n::utf8_text_width(power_source_str, 11.5f * u);

        float bat_w = 34.0f * u, bat_h = 16.0f * u;
        float bat_y = cy + 12.0f * u;
        float bat_x = rtl ? (ix + 4.0f * u) : (cx + avail_w - bat_w - 20.0f * u);

        if (rtl) {
            float rx = cx + avail_w - 16.0f * u;
            canvas.draw_text(rx - bat_lbl_w, cy + 24.0f * u, bat_lbl, title_p, 13.0f * u, "sans");
            rx -= bat_lbl_w + 10.0f * u;
            canvas.draw_text(rx - pct_w, cy + 24.0f * u, pct_str, nisaba::Paint(fill_col), 13.5f * u, "sans");
            rx -= pct_w + 10.0f * u;
            canvas.draw_text(rx - src_w, cy + 24.0f * u, power_source_str, sub_p, 11.5f * u, "sans");
        } else {
            canvas.draw_text(ix, cy + 24.0f * u, bat_lbl, title_p, 13.0f * u, "sans");
            canvas.draw_text(ix + bat_lbl_w + 10.0f * u, cy + 24.0f * u, pct_str, nisaba::Paint(fill_col), 13.5f * u, "sans");
            canvas.draw_text(ix + bat_lbl_w + pct_w + 20.0f * u, cy + 24.0f * u, power_source_str, sub_p, 11.5f * u, "sans");
        }

        canvas.stroke_round_rect(*nisaba::Rect::from_xywh(bat_x, bat_y, bat_w, bat_h), 4.0f * u, 4.0f * u, nisaba::Paint(pal.faint), nisaba::Stroke{1.2f});
        canvas.fill_round_rect(*nisaba::Rect::from_xywh(bat_x + bat_w + 1.5f * u, bat_y + 4.5f * u, 2.5f * u, 7.0f * u), 1.0f * u, 1.0f * u, nisaba::Paint(pal.faint));
        float fill_w = std::max(2.0f * u, (bat_w - 4.0f * u) * (pct / 100.0f));
        canvas.fill_round_rect(*nisaba::Rect::from_xywh(bat_x + 2.0f * u, bat_y + 2.0f * u, fill_w, bat_h - 4.0f * u), 2.5f * u, 2.5f * u, nisaba::Paint(fill_col));

        // 24-Bar Battery Level Chart
        float gx = rtl ? (ix + 34.0f * u) : ix;
        float gy = cy + 40.0f * u;
        float gw = iw - 34.0f * u, gh = 78.0f * u;
        nisaba::Color grid_col = vaxp::is_dark(pal)
            ? nisaba::Color::from_rgba8(255, 255, 255, 20)
            : nisaba::Color::from_rgba8(0, 0, 0, 16);
        for (int g = 0; g <= 2; ++g) {
            float ly = gy + static_cast<float>(g) * (gh * 0.5f);
            canvas.stroke_line(gx, ly, gx + gw, ly, nisaba::Paint(grid_col), nisaba::Stroke{1.0f});
            const char* glbl = (g == 0) ? "100%" : (g == 1 ? "50%" : "0%");
            float glx = rtl ? ix : (gx + gw + 6.0f * u);
            canvas.draw_text(glx, ly + 3.5f * u, glbl, sub_p, 9.5f * u, "sans");
        }
        constexpr int kBars = 24;
        float bgap = 4.5f * u;
        float bw = (gw - bgap * static_cast<float>(kBars - 1)) / static_cast<float>(kBars);
        float target_h = std::clamp(pct / 100.0f, 0.08f, 1.0f);
        for (int i = 0; i < kBars; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(kBars - 1);
            float bar_lvl = telem.on_ac
                ? std::clamp(target_h * (0.68f + 0.32f * t), 0.12f, 1.0f)
                : std::clamp(target_h + (1.0f - t) * (1.0f - target_h) * 0.55f, 0.08f, 1.0f);
            float bh = std::max(4.0f * u, gh * bar_lvl);
            float bx_i = gx + static_cast<float>(i) * (bw + bgap);
            nisaba::Color bcol = (i == kBars - 1) ? fill_col
                : nisaba::Color::from_rgba8(fill_col.to_color_u8().r, fill_col.to_color_u8().g, fill_col.to_color_u8().b, 185);
            canvas.fill_round_rect(*nisaba::Rect::from_xywh(bx_i, gy + gh - bh, bw, bh), 3.0f * u, 3.0f * u, nisaba::Paint(bcol));
        }
        const std::string last24_lbl = i18n::tr("power.last_24h");
        float last24_x = rtl ? (gx + gw - i18n::utf8_text_width(last24_lbl, 10.2f * u)) : gx;
        canvas.draw_text(last24_x, gy + gh + 15.0f * u, last24_lbl, sub_p, 10.2f * u, "sans");

        vaxp::draw_row_divider(canvas, cx, avail_w, cy + graph_h, pal, u);

        float hy = cy + graph_h;
        const std::string health_lbl = i18n::tr("power.battery_health");
        double cap = telem.capacity > 0 ? telem.capacity : 100.0;
        char cap_buf[32];
        snprintf(cap_buf, sizeof(cap_buf), "%.0f%%", cap);
        std::string hstr = i18n::tr(cap >= 80.0 ? "power.health_normal" : "power.health_service") +
                           "  •  " + cap_buf + "  (" +
                           i18n::tr_fmt("power.cycles", {std::to_string(telem.charge_cycles)}) + ")";
        if (rtl) {
            float hlw = i18n::utf8_text_width(health_lbl, 13.0f * u);
            canvas.draw_text(cx + avail_w - 16.0f * u - hlw, hy + health_h * 0.5f + 4.5f * u, health_lbl, title_p, 13.0f * u, "sans");
            vaxp::draw_info_circle(canvas, ix + 6.5f * u, hy + health_h * 0.5f, 6.5f * u, pal.faint, u);
            canvas.draw_text(ix + 20.0f * u, hy + health_h * 0.5f + 4.5f * u, hstr, sub_p, 12.0f * u, "sans");
        } else {
            canvas.draw_text(ix, hy + health_h * 0.5f + 4.5f * u, health_lbl, title_p, 13.0f * u, "sans");
            float hw = i18n::utf8_text_width(hstr, 12.0f * u);
            canvas.draw_text(cx + avail_w - hw - 36.0f * u, hy + health_h * 0.5f + 4.5f * u, hstr, sub_p, 12.0f * u, "sans");
            vaxp::draw_info_circle(canvas, cx + avail_w - 22.0f * u, hy + health_h * 0.5f, 6.5f * u, pal.faint, u);
        }

        cy += graph_h + health_h + 24.0f * u;
    }

    // -------------------------------------------------------------
    // 2. Energy Mode Card
    // -------------------------------------------------------------
    cy += vaxp::draw_section_header(canvas, cx, cy, i18n::tr("power.sec_energy"), pal, u, avail_w);
    {
        const float card_h = 52.0f * u;
        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, card_h), pal, u);

        const std::string prof_lbl = i18n::tr("power.perf_profile");
        float tray_w = 332.0f * u;
        float tray_h = 30.0f * u;
        float tray_x = rtl ? ix : (cx + avail_w - tray_w - 16.0f * u);
        float tray_y = cy + (card_h - tray_h) * 0.5f;

        if (rtl) {
            float plw = i18n::utf8_text_width(prof_lbl, 13.0f * u);
            canvas.draw_text(cx + avail_w - 16.0f * u - plw, cy + card_h * 0.5f + 4.5f * u, prof_lbl, title_p, 13.0f * u, "sans");
        } else {
            canvas.draw_text(ix, cy + card_h * 0.5f + 4.5f * u, prof_lbl, title_p, 13.0f * u, "sans");
        }

        size_t n = std::min<size_t>(profiles.size(), 3);
        std::vector<std::string> plabels;
        int sel_p = -1;
        for (size_t i = 0; i < n; ++i) {
            plabels.push_back(profiles[i].label);
            if (profiles[i].id == active_prof) sel_p = static_cast<int>(i);
        }
        auto prects = vaxp::draw_segmented_control(
            canvas, *nisaba::Rect::from_xywh(tray_x, tray_y, tray_w, tray_h),
            plabels, sel_p, mouse_x_, mouse_y_, pal, u, "seg:power:profile");
        for (size_t i = 0; i < n && i < prects.size(); ++i) {
            rects_profiles_.emplace_back(prects[i], profiles[i].id);
        }
        cy += card_h + 24.0f * u;
    }

    // -------------------------------------------------------------
    // 3. Session & Power Actions Card
    // -------------------------------------------------------------
    cy += vaxp::draw_section_header(canvas, cx, cy, i18n::tr("power.sec_session"), pal, u, avail_w);
    {
        const float base_h = 62.0f * u;
        const float conf_h = (pending_action_ != PowerActionId::None) ? 50.0f * u : 0.0f;
        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, base_h + conf_h), pal, u);

        struct ActionBtnDef {
            PowerActionId id;
            std::string label;
            bool destructive;
        };
        ActionBtnDef act_defs[5] = {
            {PowerActionId::Lock,     i18n::tr("power.btn_lock"),     false},
            {PowerActionId::Sleep,    i18n::tr("power.btn_sleep"),    false},
            {PowerActionId::Restart,  i18n::tr("power.btn_restart"),  false},
            {PowerActionId::PowerOff, i18n::tr("power.btn_shutdown"), true},
            {PowerActionId::Logout,   i18n::tr("power.btn_logout"),   false}
        };

        float gap = 10.0f * u;
        float btn_w = (iw - gap * 4.0f) / 5.0f;
        float btn_h = 36.0f * u; // metrics::buttonHeight = 36
        float by = cy + (base_h - btn_h) * 0.5f;
        for (int i = 0; i < 5; ++i) {
            int slot = rtl ? (4 - i) : i;
            auto br = *nisaba::Rect::from_xywh(ix + slot * (btn_w + gap), by, btn_w, btn_h);
            rects_actions_.push_back({br, act_defs[i].id, act_defs[i].label});
            bool hov = rect_contains(br, mouse_x_, mouse_y_);
            bool is_pending = (pending_action_ == act_defs[i].id);
            vaxp::draw_button(canvas, br, act_defs[i].label, hov || is_pending, false, pal, u,
                               act_defs[i].destructive || is_pending);
        }

        if (pending_action_ != PowerActionId::None) {
            vaxp::draw_row_divider(canvas, cx, avail_w, cy + base_h, pal, u);
            float cbar_y = cy + base_h;
            std::string prompt;
            if (pending_action_ == PowerActionId::PowerOff) prompt = i18n::tr("power.confirm_shutdown");
            else if (pending_action_ == PowerActionId::Restart) prompt = i18n::tr("power.confirm_restart");
            else if (pending_action_ == PowerActionId::Logout) prompt = i18n::tr("power.confirm_logout");

            float cbw = 86.0f * u;
            float cbh = 28.0f * u;
            if (rtl) {
                float pw = i18n::utf8_text_width(prompt, 12.5f * u);
                canvas.draw_text(cx + avail_w - 16.0f * u - pw, cbar_y + conf_h * 0.5f + 4.5f * u, prompt, nisaba::Paint(pal.alert), 12.5f * u, "sans");
                rect_cancel_btn_ = *nisaba::Rect::from_xywh(ix, cbar_y + (conf_h - cbh) * 0.5f, cbw, cbh);
                vaxp::draw_button(canvas, rect_cancel_btn_, i18n::tr("common.cancel"), rect_contains(rect_cancel_btn_, mouse_x_, mouse_y_), false, pal, u);
                rect_confirm_btn_ = *nisaba::Rect::from_xywh(ix + cbw + 8.0f * u, cbar_y + (conf_h - cbh) * 0.5f, cbw, cbh);
                vaxp::draw_button(canvas, rect_confirm_btn_, i18n::tr("common.confirm"), rect_contains(rect_confirm_btn_, mouse_x_, mouse_y_), false, pal, u, true);
            } else {
                canvas.draw_text(ix, cbar_y + conf_h * 0.5f + 4.5f * u, prompt, nisaba::Paint(pal.alert), 12.5f * u, "sans");
                rect_confirm_btn_ = *nisaba::Rect::from_xywh(cx + avail_w - cbw * 2.0f - 24.0f * u, cbar_y + (conf_h - cbh) * 0.5f, cbw, cbh);
                vaxp::draw_button(canvas, rect_confirm_btn_, i18n::tr("common.confirm"), rect_contains(rect_confirm_btn_, mouse_x_, mouse_y_), false, pal, u, true);
                rect_cancel_btn_ = *nisaba::Rect::from_xywh(cx + avail_w - cbw - 16.0f * u, cbar_y + (conf_h - cbh) * 0.5f, cbw, cbh);
                vaxp::draw_button(canvas, rect_cancel_btn_, i18n::tr("common.cancel"), rect_contains(rect_cancel_btn_, mouse_x_, mouse_y_), false, pal, u);
            }
        }

        if (!action_status_feedback_.empty()) {
            float fw = i18n::utf8_text_width(action_status_feedback_, 11.5f * u);
            float fx = rtl ? ix : (cx + avail_w - 16.0f * u - fw);
            canvas.draw_text(fx, cy - 10.0f * u, action_status_feedback_, nisaba::Paint(pal.mint), 11.5f * u, "sans");
        }
        cy += base_h + conf_h + 24.0f * u;
    }

    // -------------------------------------------------------------
    // 4. Idle & Sleep Management Card
    // -------------------------------------------------------------
    cy += vaxp::draw_section_header(canvas, cx, cy, i18n::tr("power.sec_idle"), pal, u, avail_w);
    {
        const float row_h = 56.0f * u;     // metrics::twoLineRowHeight = 56
        const float seg_row_h = 48.0f * u; // metrics::controlRowHeight
        const float slp_h = 3.0f * row_h + 4.0f * seg_row_h;
        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, slp_h), pal, u);

        float iy = cy;
        auto draw_toggle_row = [&](const std::string& label, const std::string& desc,
                                   std::string_view anim_key, bool checked, nisaba::Rect& out_rect) {
            if (rtl) {
                float lw = i18n::utf8_text_width(label, 13.0f * u);
                float dw = i18n::utf8_text_width(desc, 11.2f * u);
                canvas.draw_text(cx + avail_w - 16.0f * u - lw, iy + 23.0f * u, label, title_p, 13.0f * u, "sans");
                canvas.draw_text(cx + avail_w - 16.0f * u - dw, iy + 41.0f * u, desc, sub_p, 11.2f * u, "sans");
                out_rect = *nisaba::Rect::from_xywh(ix, iy + (row_h - tog_h) * 0.5f, tog_w, tog_h);
            } else {
                canvas.draw_text(ix, iy + 23.0f * u, label, title_p, 13.0f * u, "sans");
                canvas.draw_text(ix, iy + 41.0f * u, desc, sub_p, 11.2f * u, "sans");
                out_rect = *nisaba::Rect::from_xywh(cx + avail_w - tog_w - 16.0f * u, iy + (row_h - tog_h) * 0.5f, tog_w, tog_h);
            }
            vaxp::draw_switch(canvas, out_rect.left(), out_rect.top(), checked, pal, u, anim_key);
            iy += row_h;
            vaxp::draw_row_divider(canvas, cx, avail_w, iy, pal, u);
        };

        draw_toggle_row(i18n::tr("power.auto_idle_title"),
                        i18n::tr("power.auto_idle_desc"),
                        "sw:power:idle_enabled",
                        shell_cfg.idle.enabled, rect_idle_enabled_tog_);
        draw_toggle_row(i18n::tr("power.caffeine_title"),
                        i18n::tr("power.caffeine_desc"),
                        "sw:power:caffeine",
                        shell_cfg.control_center.caffeine, rect_caffeine_tog_);
        draw_toggle_row(i18n::tr("power.lock_sleep_title"),
                        i18n::tr("power.lock_sleep_desc"),
                        "sw:power:lock_before_sleep",
                        shell_cfg.idle.lock_before_sleep, rect_lock_before_sleep_tog_);

        struct PillOpt { int val; std::string label; };
        auto draw_seg_row = [&](const std::string& label, std::string_view anim_key,
                                const PillOpt* opts, int count, int active_val,
                                std::vector<std::pair<nisaba::Rect, int>>& out_rects, bool divider) {
            float tray_w = 304.0f * u;
            float tray_h = 30.0f * u;
            float tray_x = rtl ? ix : (cx + avail_w - tray_w - 16.0f * u);
            float tray_y = iy + (seg_row_h - tray_h) * 0.5f;
            if (rtl) {
                float lw = i18n::utf8_text_width(label, 13.0f * u);
                canvas.draw_text(cx + avail_w - 16.0f * u - lw, iy + seg_row_h * 0.5f + 4.5f * u, label, title_p, 13.0f * u, "sans");
            } else {
                canvas.draw_text(ix, iy + seg_row_h * 0.5f + 4.5f * u, label, title_p, 13.0f * u, "sans");
            }
            std::vector<std::string> olabels;
            int sel_o = -1;
            for (int i = 0; i < count; ++i) {
                olabels.push_back(opts[i].label);
                if (active_val == opts[i].val) sel_o = i;
            }
            auto orects = vaxp::draw_segmented_control(
                canvas, *nisaba::Rect::from_xywh(tray_x, tray_y, tray_w, tray_h),
                olabels, sel_o, mouse_x_, mouse_y_, pal, u, anim_key);
            for (int i = 0; i < count && i < static_cast<int>(orects.size()); ++i) {
                out_rects.emplace_back(orects[i], opts[i].val);
            }
            iy += seg_row_h;
            if (divider) vaxp::draw_row_divider(canvas, cx, avail_w, iy, pal, u);
        };

        const PillOpt dim_opts[5] = {{60, "1m"}, {180, "3m"}, {300, "5m"}, {600, "10m"}, {0, i18n::tr("common.off")}};
        draw_seg_row(i18n::tr("power.dim_after"), "seg:power:dim", dim_opts, 5, shell_cfg.idle.dim_timeout_sec, rects_dim_timeouts_, true);

        const PillOpt dim_pct_opts[4] = {{10, "10%"}, {15, "15%"}, {25, "25%"}, {40, "40%"}};
        draw_seg_row(i18n::tr("power.dim_brightness"), "seg:power:dim_pct", dim_pct_opts, 4, shell_cfg.idle.dim_percent, rects_dim_percents_, true);

        const PillOpt lock_opts[5] = {{120, "2m"}, {300, "5m"}, {600, "10m"}, {900, "15m"}, {0, i18n::tr("common.never")}};
        draw_seg_row(i18n::tr("power.auto_lock_after"), "seg:power:autolock", lock_opts, 5, shell_cfg.idle.lock_timeout_sec, rects_lock_timeouts_, true);

        const PillOpt suspend_opts[5] = {{600, "10m"}, {900, "15m"}, {1800, "30m"}, {3600, "1h"}, {0, i18n::tr("common.never")}};
        draw_seg_row(i18n::tr("power.auto_suspend_after"), "seg:power:autosuspend", suspend_opts, 5, shell_cfg.idle.suspend_timeout_sec, rects_suspend_timeouts_, false);

        cy += slp_h + 24.0f * u;
    }

    float total_content_h = cy - start_y;
    max_scroll_y_ = std::max(0.0f, total_content_h - content_rect.height() + 24.0f * u);
    vaxp::draw_scrollbar(canvas, content_rect, scroll_y_, max_scroll_y_, total_content_h, pal, u);
}

bool PowerView::handle_pointer_down(float x, float y) {
    auto& pwr = services::PowerService::instance();

    // 1. Check Confirmation buttons if prompt is active
    if (pending_action_ != PowerActionId::None) {
        if (rect_contains(rect_confirm_btn_, x, y)) {
            PowerActionId act = pending_action_;
            pending_action_ = PowerActionId::None;

            if (act == PowerActionId::Restart) {
                pwr.reboot();
                action_status_feedback_ = i18n::tr("power.st_rebooting");
                status_feedback_timer_ = 4.0f;
            } else if (act == PowerActionId::PowerOff) {
                pwr.power_off();
                action_status_feedback_ = i18n::tr("power.st_shutting_down");
                status_feedback_timer_ = 4.0f;
            } else if (act == PowerActionId::Logout) {
                pwr.logout();
                action_status_feedback_ = i18n::tr("power.st_logging_out");
                status_feedback_timer_ = 4.0f;
            }
            return true;
        }

        if (rect_contains(rect_cancel_btn_, x, y)) {
            pending_action_ = PowerActionId::None;
            return true;
        }
    }

    // 2. Check Profiles clicks
    for (const auto& [rect, profile_id] : rects_profiles_) {
        if (rect_contains(rect, x, y)) {
            pwr.set_profile(profile_id);
            action_status_feedback_ = i18n::tr_fmt("power.st_profile", {profile_id});
            status_feedback_timer_ = 2.5f;
            return true;
        }
    }

    // 3. Check Action buttons clicks
    for (const auto& ab : rects_actions_) {
        if (rect_contains(ab.rect, x, y)) {
            if (ab.action == PowerActionId::Lock) {
                pwr.lock_screen();
                action_status_feedback_ = i18n::tr("power.st_locked");
                status_feedback_timer_ = 2.5f;
                return true;
            } else if (ab.action == PowerActionId::Sleep) {
                pwr.suspend();
                action_status_feedback_ = i18n::tr("power.st_suspending");
                status_feedback_timer_ = 2.5f;
                return true;
            } else if (ab.action == PowerActionId::Restart || ab.action == PowerActionId::PowerOff || ab.action == PowerActionId::Logout) {
                pending_action_ = ab.action;
                return true;
            }
        }
    }

    // 4. Sovereign Idle & Sleep Management (Live Shell IPC)
    auto& cfg = services::ConfigService::instance();
    auto cur = cfg.get();

    if (rect_contains(rect_idle_enabled_tog_, x, y)) {
        cfg.set_idle_enabled(!cur.idle.enabled);
        action_status_feedback_ = i18n::tr(!cur.idle.enabled ? "power.st_idle_on" : "power.st_idle_off");
        status_feedback_timer_ = 2.5f;
        return true;
    }
    if (rect_contains(rect_caffeine_tog_, x, y)) {
        cfg.set_caffeine(!cur.control_center.caffeine);
        action_status_feedback_ = i18n::tr(!cur.control_center.caffeine ? "power.st_caffeine_on" : "power.st_caffeine_off");
        status_feedback_timer_ = 2.5f;
        return true;
    }
    if (rect_contains(rect_lock_before_sleep_tog_, x, y)) {
        cfg.set_idle_lock_before_sleep(!cur.idle.lock_before_sleep);
        action_status_feedback_ = i18n::tr(!cur.idle.lock_before_sleep ? "power.st_lock_sleep_on" : "power.st_lock_sleep_off");
        status_feedback_timer_ = 2.5f;
        return true;
    }
    for (const auto& [rect, sec] : rects_dim_timeouts_) {
        if (rect_contains(rect, x, y)) {
            cfg.set_idle_dim_timeout(sec);
            action_status_feedback_ = (sec > 0)
                ? i18n::tr_fmt("power.st_dim_min", {std::to_string(sec / 60)})
                : i18n::tr("power.st_dim_off");
            status_feedback_timer_ = 2.5f;
            return true;
        }
    }
    for (const auto& [rect, pct] : rects_dim_percents_) {
        if (rect_contains(rect, x, y)) {
            cfg.set_idle_dim_percent(pct);
            action_status_feedback_ = i18n::tr_fmt("power.st_dim_lvl", {std::to_string(pct)});
            status_feedback_timer_ = 2.5f;
            return true;
        }
    }
    for (const auto& [rect, sec] : rects_lock_timeouts_) {
        if (rect_contains(rect, x, y)) {
            cfg.set_idle_lock_timeout(sec);
            action_status_feedback_ = (sec > 0)
                ? i18n::tr_fmt("power.st_autolock_min", {std::to_string(sec / 60)})
                : i18n::tr("power.st_autolock_never");
            status_feedback_timer_ = 2.5f;
            return true;
        }
    }
    for (const auto& [rect, sec] : rects_suspend_timeouts_) {
        if (rect_contains(rect, x, y)) {
            cfg.set_idle_suspend_timeout(sec);
            action_status_feedback_ = (sec > 0)
                ? i18n::tr_fmt("power.st_autosuspend_min", {std::to_string(sec / 60)})
                : i18n::tr("power.st_autosuspend_never");
            status_feedback_timer_ = 2.5f;
            return true;
        }
    }

    return false;
}

} // namespace settings
