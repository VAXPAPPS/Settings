#include "settings/views/bluetooth_view.hpp"
#include "settings/i18n.hpp"
#include "settings/vaxp_ui.hpp"
#include "settings/vector_icons.hpp"
#include "nisaba/canvas/paint.hpp"
#include <algorithm>
#include <cmath>

namespace settings {

BluetoothView::BluetoothView() {
    auto& bt = services::BluetoothService::instance();
    bt.init();
    bt_enabled_ = bt.is_powered();
}

void BluetoothView::update(float dt) {
    pulse_anim_ += dt * 1.15f;
    if (pulse_anim_ >= 1.0f) {
        pulse_anim_ -= std::floor(pulse_anim_);
    }
    if (scan_feedback_timer_ > 0.0f) {
        scan_feedback_timer_ = std::max(0.0f, scan_feedback_timer_ - dt);
    }
}

std::string BluetoothView::get_status_badge() const {
    auto& bt = services::BluetoothService::instance();
    if (!bt.is_powered()) return i18n::tr("common.off");
    auto devs = bt.get_devices();
    int connected_count = 0;
    for (const auto& d : devs) {
        if (d.connected) connected_count++;
    }
    if (connected_count > 0) {
        return i18n::tr_fmt(connected_count == 1 ? "bluetooth.one_device" : "bluetooth.many_devices",
                            {std::to_string(connected_count)});
    }
    return i18n::tr("common.on");
}

void BluetoothView::render(nisaba::gpu::GpuCanvas& canvas, const nisaba::Rect& content_rect, const Palette& pal, const UnitScale& scale) {
    hit_devices_.clear();
    auto& bt = services::BluetoothService::instance();
    bt_enabled_ = bt.is_powered();

    const float u = scale.u;
    const bool rtl = i18n::is_rtl();
    auto col = vaxp::compute_column(content_rect, u);
    const float cx = col.x;
    const float avail_w = col.w;
    float cy = content_rect.top() + 12.0f * u;

    nisaba::Paint title_p(pal.ink);
    nisaba::Paint sub_p(pal.faint);

    // 1. VAXP Bluetooth Header Card
    const bool has_adapter = bt.has_adapter();
    const float hdr_row_h = 64.0f * u;
    const float disc_row_h = 48.0f * u;
    const float top_card_h = (has_adapter && bt_enabled_) ? (hdr_row_h + disc_row_h) : hdr_row_h;
    auto top_card = *nisaba::Rect::from_xywh(cx, cy, avail_w, top_card_h);
    vaxp::draw_group_box(canvas, top_card, pal, u);

    float badge_sz = 36.0f * u;
    float bx = rtl ? (cx + avail_w - 16.0f * u - badge_sz) : (cx + 16.0f * u);
    float by = cy + (hdr_row_h - badge_sz) * 0.5f;
    vaxp::draw_icon_badge(canvas, bx, by, badge_sz, nisaba::Color::from_rgba8(0x00, 0x67, 0xFF, 255), u);
    VectorIcons::draw_bluetooth(canvas, bx + badge_sz * 0.5f, by + badge_sz * 0.5f, 10.5f * u, nisaba::Color::WHITE);

    std::string adapter_sub = i18n::tr("bluetooth.no_adapter");
    if (has_adapter) {
        std::string aname = bt.adapter_name();
        if (!bt_enabled_) {
            adapter_sub = i18n::tr("bluetooth.turned_off");
        } else if (!aname.empty()) {
            adapter_sub = i18n::tr_fmt("bluetooth.adapter_prefix", {aname});
        } else {
            adapter_sub = i18n::tr("bluetooth.radio_active");
        }
    }

    const std::string bt_title = i18n::tr("bluetooth.title");
    float title_x = rtl ? (bx - 14.0f * u - i18n::utf8_text_width(bt_title, 14.5f * u))
                        : (bx + badge_sz + 14.0f * u);
    float sub_x = rtl ? (bx - 14.0f * u - i18n::utf8_text_width(adapter_sub, 11.5f * u))
                      : (bx + badge_sz + 14.0f * u);
    canvas.draw_text(title_x, cy + 28.0f * u, bt_title, title_p, 14.5f * u, "sans");
    canvas.draw_text(sub_x, cy + 46.0f * u, adapter_sub, sub_p, 11.5f * u, "sans");

    if (has_adapter) {
        float tog_w = 38.0f * u;
        float tog_h = 20.0f * u;
        float tog_x = rtl ? (cx + 16.0f * u) : (cx + avail_w - tog_w - 16.0f * u);
        float tog_y = cy + (hdr_row_h - tog_h) * 0.5f;
        rect_master_toggle_ = *nisaba::Rect::from_xywh(tog_x, tog_y, tog_w, tog_h);
        vaxp::draw_switch(canvas, tog_x, tog_y, bt_enabled_, pal, u, "sw:bt_master");
    } else {
        rect_master_toggle_ = {};
    }

    if (!has_adapter || !bt_enabled_) {
        rect_discovery_btn_ = {};
        cy += top_card_h + 16.0f * u;
        auto off_card = *nisaba::Rect::from_xywh(cx, cy, avail_w, 96.0f * u);
        vaxp::draw_group_box(canvas, off_card, pal, u);
        VectorIcons::draw_bluetooth(canvas, cx + avail_w * 0.5f, cy + 36.0f * u, 14.0f * u, pal.muted);
        const std::string empty_msg = has_adapter ? i18n::tr("bluetooth.turned_off") : i18n::tr("bluetooth.no_adapter_avail");
        float mw = i18n::utf8_text_width(empty_msg, 13.0f * u);
        canvas.draw_text(cx + (avail_w - mw) * 0.5f, cy + 68.0f * u, empty_msg, sub_p, 13.0f * u, "sans");
        return;
    }

    // Divider + Discovery Action Row
    vaxp::draw_row_divider(canvas, cx, avail_w, cy + hdr_row_h, pal, u);
    float ry = cy + hdr_row_h;
    const bool discovering = bt.is_discovering();
    const bool show_spinner = discovering || (scan_feedback_timer_ > 0.0f);

    if (show_spinner) {
        const std::string scan_msg = i18n::tr("bluetooth.scanning_nearby");
        float sp_x = rtl ? (cx + avail_w - 24.0f * u) : (cx + 24.0f * u);
        float tx = rtl ? (cx + avail_w - 39.0f * u - i18n::utf8_text_width(scan_msg, 12.5f * u))
                       : (cx + 39.0f * u);
        vaxp::draw_activity_spinner(canvas, sp_x, ry + disc_row_h * 0.5f,
                                    6.8f * u, pulse_anim_, pal.faint, u);
        canvas.draw_text(tx, ry + disc_row_h * 0.5f + 4.5f * u,
                         scan_msg, nisaba::Paint(pal.faint), 12.5f * u, "sans");
    } else {
        const std::string ready_msg = i18n::tr("bluetooth.radio_ready");
        float tx = rtl ? (cx + avail_w - 16.0f * u - i18n::utf8_text_width(ready_msg, 12.5f * u))
                       : (cx + 16.0f * u);
        canvas.draw_text(tx, ry + disc_row_h * 0.5f + 4.5f * u,
                         ready_msg, sub_p, 12.5f * u, "sans");
    }

    const std::string btn_lbl = show_spinner
        ? (discovering ? i18n::tr("common.stop_scan") : i18n::tr("common.scanning"))
        : i18n::tr("common.rescan");
    float btn_tw = i18n::utf8_text_width(btn_lbl, 12.2f * u);
    float disc_btn_w = show_spinner ? std::max(108.0f * u, btn_tw + 42.0f * u)
                                    : std::max(88.0f * u, btn_tw + 28.0f * u);
    float disc_btn_h = 28.0f * u;
    float disc_btn_x = rtl ? (cx + 16.0f * u) : (cx + avail_w - disc_btn_w - 16.0f * u);
    float disc_btn_y = ry + (disc_row_h - disc_btn_h) * 0.5f;
    rect_discovery_btn_ = *nisaba::Rect::from_xywh(disc_btn_x, disc_btn_y, disc_btn_w, disc_btn_h);
    bool btn_hov = rect_contains(rect_discovery_btn_, mouse_x_, mouse_y_);
    if (show_spinner) {
        float rad = std::min(10.0f * u, disc_btn_h * 0.36f);
        canvas.fill_round_rect(rect_discovery_btn_, rad, rad, nisaba::Paint(vaxp::button_fill(pal, btn_hov)));
        float spin_x = rtl ? (disc_btn_x + disc_btn_w - 17.0f * u) : (disc_btn_x + 17.0f * u);
        float lbl_x = rtl ? (disc_btn_x + disc_btn_w - 31.0f * u - btn_tw) : (disc_btn_x + 31.0f * u);
        vaxp::draw_activity_spinner(canvas, spin_x, disc_btn_y + disc_btn_h * 0.5f,
                                    6.2f * u, pulse_anim_, pal.faint, u);
        canvas.draw_text(lbl_x, disc_btn_y + disc_btn_h * 0.5f + 4.2f * u,
                         btn_lbl, nisaba::Paint(pal.ink), 12.2f * u, "sans");
    } else {
        vaxp::draw_button(canvas, rect_discovery_btn_, btn_lbl, btn_hov, false, pal, u);
    }

    cy += top_card_h + 24.0f * u;

    // 2. VAXP List Card: My Devices (real BlueZ devices only)
    float sec_y = cy;
    const std::string sec_lbl = i18n::tr("bluetooth.devices");
    cy += vaxp::draw_section_header(canvas, cx, cy, sec_lbl, pal, u, avail_w);
    if (show_spinner) {
        float sec_tw = i18n::utf8_text_width(sec_lbl, 12.5f * u);
        float sp_x = rtl ? (cx + avail_w - 16.0f * u - sec_tw - 14.0f * u)
                         : (cx + 16.0f * u + sec_tw + 14.0f * u);
        vaxp::draw_activity_spinner(canvas, sp_x, sec_y + 13.0f * u,
                                    6.2f * u, pulse_anim_, pal.faint, u);
    }

    auto devs = bt.get_devices();
    if (devs.empty()) {
        const float empty_h = 44.0f * u;
        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, empty_h), pal, u);
        const std::string empty_lbl = discovering ? i18n::tr("bluetooth.searching") : i18n::tr("bluetooth.no_devices");
        float ex = rtl ? (cx + avail_w - 16.0f * u - i18n::utf8_text_width(empty_lbl, 12.8f * u))
                       : (cx + 16.0f * u);
        canvas.draw_text(ex, cy + empty_h * 0.5f + 4.5f * u,
                         empty_lbl, nisaba::Paint(pal.muted), 12.8f * u, "sans");
        return;
    }

    const size_t count = std::min<size_t>(devs.size(), 12);
    const float row_h = 54.0f * u;
    auto list_card = *nisaba::Rect::from_xywh(cx, cy, avail_w, static_cast<float>(count) * row_h);
    vaxp::draw_group_box(canvas, list_card, pal, u);

    const std::string lbl_connected = i18n::tr("common.connected");
    const std::string lbl_paired = i18n::tr("common.paired");
    const std::string lbl_available = i18n::tr("common.available");
    const std::string lbl_connect = i18n::tr("common.connect");
    const std::string lbl_disconnect = i18n::tr("common.disconnect");

    for (size_t i = 0; i < count; ++i) {
        const auto& d = devs[i];
        auto item_rect = *nisaba::Rect::from_xywh(cx, cy, avail_w, row_h);
        hit_devices_.push_back({item_rect, d.object_path, d.connected});

        bool is_hov = rect_contains(item_rect, mouse_x_, mouse_y_);
        if (is_hov) {
            auto hov_r = *nisaba::Rect::from_xywh(cx + 4.0f * u, cy + 2.0f * u, avail_w - 8.0f * u, row_h - 4.0f * u);
            canvas.fill_round_rect(hov_r, 10.0f * u, 10.0f * u, nisaba::Paint(vaxp::hover_fill(pal)));
        }

        float ic_cx = rtl ? (cx + avail_w - 28.0f * u) : (cx + 28.0f * u);
        float ic_cy = cy + row_h * 0.5f;
        canvas.fill_circle(ic_cx, ic_cy, 14.0f * u, nisaba::Paint(vaxp::recessed_fill(pal)));
        VectorIcons::draw_bluetooth(canvas, ic_cx, ic_cy, 7.8f * u, d.connected ? pal.mint : pal.faint);

        const std::string& disp_name = !d.name.empty() ? d.name : d.address;
        const std::string& sub_status = d.connected ? lbl_connected : (d.paired ? lbl_paired : lbl_available);
        float name_x = rtl ? (cx + avail_w - 52.0f * u - i18n::utf8_text_width(disp_name, 13.0f * u))
                           : (cx + 52.0f * u);
        float sub_sx = rtl ? (cx + avail_w - 52.0f * u - i18n::utf8_text_width(sub_status, 11.2f * u))
                           : (cx + 52.0f * u);
        canvas.draw_text(name_x, cy + 23.0f * u, disp_name, title_p, 13.0f * u, "sans");
        canvas.draw_text(sub_sx, cy + 40.0f * u, sub_status,
                         d.connected ? nisaba::Paint(pal.mint) : sub_p, 11.2f * u, "sans");

        if (is_hov) {
            const std::string& act_lbl = d.connected ? lbl_disconnect : lbl_connect;
            float act_w = std::max(88.0f * u, i18n::utf8_text_width(act_lbl, 12.2f * u) + 24.0f * u);
            float act_h = 26.0f * u;
            float act_x = rtl ? (cx + 16.0f * u) : (cx + avail_w - act_w - 16.0f * u);
            auto act_r = *nisaba::Rect::from_xywh(act_x, cy + (row_h - act_h) * 0.5f, act_w, act_h);
            vaxp::draw_button(canvas, act_r, act_lbl, true, false, pal, u);
        } else {
            const std::string& st_txt = d.connected ? lbl_connected : lbl_connect;
            float tw = i18n::utf8_text_width(st_txt, 12.0f * u);
            float st_x = rtl ? (cx + 16.0f * u) : (cx + avail_w - tw - 16.0f * u);
            canvas.draw_text(st_x, cy + row_h * 0.5f + 4.0f * u, st_txt,
                             d.connected ? nisaba::Paint(pal.mint) : sub_p, 12.0f * u, "sans");
        }

        if (i + 1 < count) {
            vaxp::draw_row_divider(canvas, cx, avail_w, cy + row_h, pal, u, rtl ? 16.0f : 52.0f);
        }
        cy += row_h;
    }
}

bool BluetoothView::handle_pointer_down(float x, float y) {
    if (rect_master_toggle_.width() > 0.0f && rect_contains(rect_master_toggle_, x, y)) {
        auto& bt = services::BluetoothService::instance();
        bt.set_powered(!bt_enabled_);
        bt_enabled_ = !bt_enabled_;
        return true;
    }

    if (rect_discovery_btn_.width() > 0.0f && rect_contains(rect_discovery_btn_, x, y)) {
        auto& bt = services::BluetoothService::instance();
        if (bt.is_discovering()) {
            scan_feedback_timer_ = 0.0f;
            bt.stop_discovery();
        } else {
            scan_feedback_timer_ = 3.5f;
            bt.start_discovery();
        }
        return true;
    }

    for (const auto& hit : hit_devices_) {
        if (rect_contains(hit.rect, x, y)) {
            auto& bt = services::BluetoothService::instance();
            if (hit.connected) {
                bt.disconnect_device(hit.object_path);
            } else {
                bt.connect_device(hit.object_path);
            }
            return true;
        }
    }
    return false;
}

void BluetoothView::handle_pointer_move(float x, float y) {
    mouse_x_ = x;
    mouse_y_ = y;
}

} // namespace settings
