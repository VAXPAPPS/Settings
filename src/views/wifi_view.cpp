#include "settings/views/wifi_view.hpp"
#include "settings/i18n.hpp"
#include "settings/vaxp_ui.hpp"
#include "settings/vector_icons.hpp"
#include "nisaba/canvas/paint.hpp"
#include <algorithm>
#include <cmath>

namespace settings {

WifiView::WifiView() {
    auto& net = services::NetworkService::instance();
    net.init();
    wifi_enabled_ = net.is_wifi_enabled();
}

void WifiView::update(float dt) {
    radar_anim_ += dt * 1.15f;
    if (radar_anim_ >= 1.0f) {
        radar_anim_ -= std::floor(radar_anim_);
    }
    if (scan_timer_ > 0.0f) {
        scan_timer_ = std::max(0.0f, scan_timer_ - dt);
    }
}

std::string WifiView::get_status_badge() const {
    auto& net = services::NetworkService::instance();
    if (!net.is_wifi_enabled()) return i18n::tr("common.off");
    if (net.is_wifi() && net.is_connected()) {
        std::string name = net.active_connection_name();
        return name.empty() ? i18n::tr("common.connected") : name;
    }
    return i18n::tr("common.disconnected");
}

void WifiView::render(nisaba::gpu::GpuCanvas& canvas, const nisaba::Rect& content_rect, const Palette& pal, const UnitScale& scale) {
    hit_aps_.clear();
    auto& net = services::NetworkService::instance();
    wifi_enabled_ = net.is_wifi_enabled();

    const float u = scale.u;
    const bool rtl = i18n::is_rtl();
    auto col = vaxp::compute_column(content_rect, u);
    const float cx = col.x;
    const float avail_w = col.w;
    float cy = content_rect.top() + 12.0f * u;

    nisaba::Paint title_p(pal.ink);
    nisaba::Paint sub_p(pal.faint);

    // 1. VAXP Wi-Fi Header Card (Icon + Title + Master Switch + Active Network)
    const float hdr_row_h = 64.0f * u;
    const float conn_row_h = 56.0f * u;
    const float top_card_h = wifi_enabled_ ? (hdr_row_h + conn_row_h) : hdr_row_h;
    auto top_card = *nisaba::Rect::from_xywh(cx, cy, avail_w, top_card_h);
    vaxp::draw_group_box(canvas, top_card, pal, u);

    float badge_sz = 36.0f * u;
    float bx = rtl ? (cx + avail_w - 16.0f * u - badge_sz) : (cx + 16.0f * u);
    float by = cy + (hdr_row_h - badge_sz) * 0.5f;
    vaxp::draw_icon_badge(canvas, bx, by, badge_sz, nisaba::Color::from_rgba8(0x00, 0x67, 0xFF, 255), u);
    VectorIcons::draw_wifi(canvas, bx + badge_sz * 0.5f, by + badge_sz * 0.5f, 10.5f * u, nisaba::Color::WHITE);

    const std::string wifi_title = i18n::tr("wifi.title");
    const std::string wifi_sub = i18n::tr("wifi.subtitle");
    float title_x = rtl ? (bx - 14.0f * u - i18n::utf8_text_width(wifi_title, 14.5f * u))
                        : (bx + badge_sz + 14.0f * u);
    float sub_x = rtl ? (bx - 14.0f * u - i18n::utf8_text_width(wifi_sub, 11.5f * u))
                      : (bx + badge_sz + 14.0f * u);
    canvas.draw_text(title_x, cy + 28.0f * u, wifi_title, title_p, 14.5f * u, "sans");
    canvas.draw_text(sub_x, cy + 46.0f * u, wifi_sub, sub_p, 11.5f * u, "sans");

    float tog_w = 38.0f * u;
    float tog_h = 20.0f * u;
    float tog_x = rtl ? (cx + 16.0f * u) : (cx + avail_w - tog_w - 16.0f * u);
    float tog_y = cy + (hdr_row_h - tog_h) * 0.5f;
    rect_master_toggle_ = *nisaba::Rect::from_xywh(tog_x, tog_y, tog_w, tog_h);
    vaxp::draw_switch(canvas, tog_x, tog_y, wifi_enabled_, pal, u, "sw:wifi_master");

    if (!wifi_enabled_) {
        rect_rescan_btn_ = {};
        cy += top_card_h + 16.0f * u;
        auto off_card = *nisaba::Rect::from_xywh(cx, cy, avail_w, 96.0f * u);
        vaxp::draw_group_box(canvas, off_card, pal, u);
        VectorIcons::draw_wifi(canvas, cx + avail_w * 0.5f, cy + 36.0f * u, 14.0f * u, pal.muted);
        const std::string off_msg = i18n::tr("wifi.turned_off");
        float off_w = i18n::utf8_text_width(off_msg, 13.0f * u);
        canvas.draw_text(cx + (avail_w - off_w) * 0.5f, cy + 68.0f * u, off_msg, sub_p, 13.0f * u, "sans");
        return;
    }

    // Divider + Active Network Row
    vaxp::draw_row_divider(canvas, cx, avail_w, cy + hdr_row_h, pal, u);
    float ry = cy + hdr_row_h;

    auto aps = net.get_access_points();
    const bool is_conn = net.is_wifi() && net.is_connected();
    std::string ssid = is_conn ? net.active_connection_name() : "";
    if (ssid.empty()) ssid = is_conn ? i18n::tr("common.connected") : i18n::tr("common.not_connected");

    nisaba::Color dot_col = is_conn ? pal.success : pal.muted;
    float dot_cx = rtl ? (cx + avail_w - 22.0f * u) : (cx + 22.0f * u);
    canvas.fill_circle(dot_cx, ry + 22.0f * u, 4.0f * u, nisaba::Paint(dot_col));
    float ssid_x = rtl ? (cx + avail_w - 36.0f * u - i18n::utf8_text_width(ssid, 13.5f * u))
                       : (cx + 36.0f * u);
    canvas.draw_text(ssid_x, ry + 26.0f * u, ssid, title_p, 13.5f * u, "sans");

    std::string detail_line = i18n::tr("wifi.no_active_conn");
    if (is_conn) {
        uint32_t active_freq = 0;
        uint8_t active_sig = net.wifi_signal_strength();
        for (const auto& ap : aps) {
            if (ap.connected || (!ssid.empty() && ap.ssid == ssid)) {
                active_freq = ap.frequency;
                if (ap.strength > 0) active_sig = ap.strength;
                break;
            }
        }
        detail_line = i18n::tr("common.connected");
        if (active_freq > 0) {
            detail_line += (active_freq >= 4900) ? "  •  5 GHz" : "  •  2.4 GHz";
        }
        if (active_sig > 0) {
            detail_line += "  •  " + std::to_string(active_sig) + "%";
        }
    }
    float detail_x = rtl ? (cx + avail_w - 36.0f * u - i18n::utf8_text_width(detail_line, 11.2f * u))
                         : (cx + 36.0f * u);
    canvas.draw_text(detail_x, ry + 43.0f * u, detail_line, sub_p, 11.2f * u, "sans");

    const bool scanning = (scan_timer_ > 0.0f);
    const std::string scan_lbl = scanning ? i18n::tr("common.scanning") : i18n::tr("common.rescan");
    float scan_tw = i18n::utf8_text_width(scan_lbl, 12.2f * u);
    float scan_btn_w = scanning ? std::max(98.0f * u, scan_tw + 42.0f * u)
                                : std::max(82.0f * u, scan_tw + 28.0f * u);
    float scan_btn_h = 28.0f * u;
    float scan_btn_x = rtl ? (cx + 16.0f * u) : (cx + avail_w - scan_btn_w - 16.0f * u);
    float scan_btn_y = ry + (conn_row_h - scan_btn_h) * 0.5f;
    rect_rescan_btn_ = *nisaba::Rect::from_xywh(scan_btn_x, scan_btn_y, scan_btn_w, scan_btn_h);
    bool btn_hov = !scanning && rect_contains(rect_rescan_btn_, mouse_x_, mouse_y_);
    if (scanning) {
        float rad = std::min(10.0f * u, scan_btn_h * 0.36f);
        canvas.fill_round_rect(rect_rescan_btn_, rad, rad, nisaba::Paint(vaxp::button_fill(pal, false)));
        float spin_x = rtl ? (scan_btn_x + scan_btn_w - 17.0f * u) : (scan_btn_x + 17.0f * u);
        float lbl_x = rtl ? (scan_btn_x + scan_btn_w - 30.0f * u - scan_tw) : (scan_btn_x + 30.0f * u);
        vaxp::draw_activity_spinner(canvas, spin_x, scan_btn_y + scan_btn_h * 0.5f,
                                    6.5f * u, radar_anim_, pal.faint, u);
        canvas.draw_text(lbl_x, scan_btn_y + scan_btn_h * 0.5f + 4.2f * u,
                         scan_lbl, nisaba::Paint(pal.faint), 12.2f * u, "sans");
    } else {
        vaxp::draw_button(canvas, rect_rescan_btn_, scan_lbl, btn_hov, false, pal, u);
    }

    cy += top_card_h + 24.0f * u;

    // 2. VAXP List Card: Available Networks (real NetworkManager scan results only)
    float sec_y = cy;
    const std::string sec_lbl = i18n::tr("wifi.available_networks");
    cy += vaxp::draw_section_header(canvas, cx, cy, sec_lbl, pal, u, avail_w);
    if (scanning) {
        float sec_tw = i18n::utf8_text_width(sec_lbl, 12.5f * u);
        float sp_x = rtl ? (cx + avail_w - 16.0f * u - sec_tw - 14.0f * u)
                         : (cx + 16.0f * u + sec_tw + 14.0f * u);
        vaxp::draw_activity_spinner(canvas, sp_x, sec_y + 13.0f * u,
                                    6.2f * u, radar_anim_, pal.faint, u);
    }

    const float row_h = 44.0f * u;
    if (aps.empty()) {
        auto empty_card = *nisaba::Rect::from_xywh(cx, cy, avail_w, row_h);
        vaxp::draw_group_box(canvas, empty_card, pal, u);
        const std::string empty_lbl = i18n::tr("wifi.no_networks");
        float ex = rtl ? (cx + avail_w - 16.0f * u - i18n::utf8_text_width(empty_lbl, 12.8f * u))
                       : (cx + 16.0f * u);
        canvas.draw_text(ex, cy + row_h * 0.5f + 4.5f * u,
                         empty_lbl, nisaba::Paint(pal.muted), 12.8f * u, "sans");
        return;
    }

    const size_t count = std::min<size_t>(aps.size(), 12);
    auto list_card = *nisaba::Rect::from_xywh(cx, cy, avail_w, static_cast<float>(count) * row_h);
    vaxp::draw_group_box(canvas, list_card, pal, u);

    const std::string lbl_connected = i18n::tr("common.connected");
    const std::string lbl_connect = i18n::tr("common.connect");

    for (size_t i = 0; i < count; ++i) {
        const auto& ap = aps[i];
        auto item_rect = *nisaba::Rect::from_xywh(cx, cy, avail_w, row_h);
        hit_aps_.push_back({item_rect, ap.ssid, ap.bssid});

        bool is_hov = rect_contains(item_rect, mouse_x_, mouse_y_);
        if (is_hov) {
            auto hov_r = *nisaba::Rect::from_xywh(cx + 4.0f * u, cy + 2.0f * u, avail_w - 8.0f * u, row_h - 4.0f * u);
            canvas.fill_round_rect(hov_r, 10.0f * u, 10.0f * u, nisaba::Paint(vaxp::hover_fill(pal)));
        }

        if (ap.connected) {
            float chk_x = rtl ? (cx + avail_w - 24.0f * u) : (cx + 24.0f * u);
            vaxp::draw_checkmark(canvas, chk_x, cy + row_h * 0.5f, 6.0f * u, pal.mint, u);
        }

        float ap_x = rtl ? (cx + avail_w - 42.0f * u - i18n::utf8_text_width(ap.ssid, 13.0f * u))
                         : (cx + 42.0f * u);
        canvas.draw_text(ap_x, cy + row_h * 0.5f + 4.5f * u, ap.ssid, title_p, 13.0f * u, "sans");

        if (rtl) {
            float left_x = cx + 16.0f * u;
            vaxp::draw_info_circle(canvas, left_x + 7.0f * u, cy + row_h * 0.5f, 6.2f * u, pal.faint, u);
            left_x += 24.0f * u;

            VectorIcons::draw_wifi(canvas, left_x + 6.0f * u, cy + row_h * 0.5f, 7.8f * u, ap.connected ? pal.mint : pal.faint);
            left_x += 24.0f * u;

            if (ap.secured) {
                VectorIcons::draw_lock(canvas, left_x + 4.0f * u, cy + row_h * 0.5f, 5.2f * u, pal.muted);
                left_x += 18.0f * u;
            }

            if (ap.connected) {
                canvas.draw_text(left_x + 4.0f * u, cy + row_h * 0.5f + 4.0f * u, lbl_connected, nisaba::Paint(pal.mint), 11.5f * u, "sans");
            } else if (is_hov) {
                canvas.draw_text(left_x + 4.0f * u, cy + row_h * 0.5f + 4.0f * u, lbl_connect, sub_p, 11.5f * u, "sans");
            }
        } else {
            float right_x = cx + avail_w - 16.0f * u;
            vaxp::draw_info_circle(canvas, right_x - 7.0f * u, cy + row_h * 0.5f, 6.2f * u, pal.faint, u);
            right_x -= 24.0f * u;

            VectorIcons::draw_wifi(canvas, right_x - 6.0f * u, cy + row_h * 0.5f, 7.8f * u, ap.connected ? pal.mint : pal.faint);
            right_x -= 24.0f * u;

            if (ap.secured) {
                VectorIcons::draw_lock(canvas, right_x - 4.0f * u, cy + row_h * 0.5f, 5.2f * u, pal.muted);
                right_x -= 18.0f * u;
            }

            if (ap.connected) {
                float tw = i18n::utf8_text_width(lbl_connected, 11.5f * u);
                canvas.draw_text(right_x - tw - 4.0f * u, cy + row_h * 0.5f + 4.0f * u, lbl_connected, nisaba::Paint(pal.mint), 11.5f * u, "sans");
            } else if (is_hov) {
                float tw = i18n::utf8_text_width(lbl_connect, 11.5f * u);
                canvas.draw_text(right_x - tw - 4.0f * u, cy + row_h * 0.5f + 4.0f * u, lbl_connect, sub_p, 11.5f * u, "sans");
            }
        }

        if (i + 1 < count) {
            vaxp::draw_row_divider(canvas, cx, avail_w, cy + row_h, pal, u, rtl ? 16.0f : 42.0f);
        }
        cy += row_h;
    }
}

bool WifiView::handle_pointer_down(float x, float y) {
    if (rect_contains(rect_master_toggle_, x, y)) {
        auto& net = services::NetworkService::instance();
        net.set_wifi_enabled(!wifi_enabled_);
        wifi_enabled_ = !wifi_enabled_;
        return true;
    }

    if (rect_rescan_btn_.width() > 0.0f && rect_contains(rect_rescan_btn_, x, y)) {
        scan_timer_ = 3.5f;
        services::NetworkService::instance().scan_wifi();
        return true;
    }

    for (const auto& hit : hit_aps_) {
        if (rect_contains(hit.rect, x, y)) {
            services::NetworkService::instance().connect_network(hit.ssid);
            return true;
        }
    }
    return false;
}

void WifiView::handle_pointer_move(float x, float y) {
    mouse_x_ = x;
    mouse_y_ = y;
}

} // namespace settings
