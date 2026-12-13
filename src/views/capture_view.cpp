#include "settings/views/capture_view.hpp"
#include "settings/i18n.hpp"
#include "settings/vaxp_ui.hpp"
#include "settings/services/config_service.hpp"
#include "settings/services/output_manager_service.hpp"
#include "settings/vector_icons.hpp"
#include "nisaba/canvas/paint.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <thread>

namespace settings {

namespace {

bool rect_hit(const nisaba::Rect& r, float x, float y) noexcept {
    return r.width() > 0.0f && r.height() > 0.0f &&
           x >= r.left() && x <= r.right() && y >= r.top() && y <= r.bottom();
}

std::string shell_escape_single(const std::string& s) {
    std::string out = "'";
    for (char c : s) {
        if (c == '\'') out += "'\\''";
        else out += c;
    }
    out += "'";
    return out;
}

} // namespace

CaptureView::CaptureView() = default;

int CaptureView::detect_display_hz() {
    auto head = services::OutputManagerService::instance().get_primary_head();
    if (head) {
        if (const auto* mode = head->current_mode(); mode && mode->refresh_mHz > 0) {
            int hz = static_cast<int>(std::lround(mode->refresh_hz()));
            return std::clamp(hz, 24, 240);
        }
    }
    return 60;
}

std::string CaptureView::format_display_path(const std::string& raw, const std::string& default_subpath) {
    const char* home_env = std::getenv("HOME");
    std::string home = home_env ? std::string(home_env) : "";
    std::string p = raw;
    if (p.empty()) {
        p = home.empty() ? default_subpath : (home + "/" + default_subpath);
    }
    if (!home.empty() && p.rfind(home, 0) == 0) {
        p = "~" + p.substr(home.size());
    }
    if (p.size() > 38) {
        p = "..." + p.substr(p.size() - 35);
    }
    return p;
}

void CaptureView::launch_folder_picker(bool for_video, const std::string& initial_dir) {
    if (picking_folder_.exchange(true)) return;
    std::string title = i18n::tr(for_video ? "capture.sel_rec_folder" : "capture.sel_ss_folder");
    std::thread([this, for_video, initial_dir, title = std::move(title)]() {
        std::string start_dir = initial_dir;
        if (start_dir.empty()) {
            if (const char* home = std::getenv("HOME")) {
                start_dir = std::string(home) + (for_video ? "/Videos/Recordings" : "/Pictures/Screenshots");
            }
        }
        std::error_code ec;
        if (!start_dir.empty()) {
            std::filesystem::create_directories(start_dir, ec);
        }

        std::string cmd = "zenity --file-selection --directory --title=";
        cmd += shell_escape_single(title);
        if (!start_dir.empty()) {
            cmd += " --filename=" + shell_escape_single(start_dir + "/");
        }
        cmd += " 2>/dev/null";

        FILE* pipe = ::popen(cmd.c_str(), "r");
        std::string picked;
        if (pipe) {
            char buf[512];
            while (std::fgets(buf, sizeof(buf), pipe)) {
                picked += buf;
            }
            ::pclose(pipe);
        }
        while (!picked.empty() && (picked.back() == '\n' || picked.back() == '\r' || picked.back() == '/')) {
            if (picked.size() == 1 && picked.back() == '/') break;
            picked.pop_back();
        }
        if (!picked.empty() && std::filesystem::is_directory(picked, ec)) {
            if (for_video) {
                services::ConfigService::instance().set_capture_video_dir(picked);
            } else {
                services::ConfigService::instance().set_capture_screenshot_dir(picked);
            }
        }
        picking_folder_.store(false);
    }).detach();
}

void CaptureView::apply_img_quality_from_x(float x) {
    if (rect_img_quality_slider_.width() <= 1.0f) return;
    float t = std::clamp((x - rect_img_quality_slider_.left()) / rect_img_quality_slider_.width(), 0.0f, 1.0f);
    int q = static_cast<int>(std::lround(50.0f + t * 50.0f));
    services::ConfigService::instance().set_capture_screenshot_quality(q);
}

void CaptureView::update(float dt) {
    scroll_y_ += (target_scroll_y_ - scroll_y_) * std::min(1.0f, dt * 15.0f);
}

bool CaptureView::handle_scroll(float /*x*/, float /*y*/, float dy) {
    target_scroll_y_ = std::clamp(target_scroll_y_ - dy * 45.0f, 0.0f, max_scroll_y_);
    return true;
}

void CaptureView::render(nisaba::gpu::GpuCanvas& canvas, const nisaba::Rect& content_rect,
                         const Palette& pal, const UnitScale& scale) {
    rects_video_fps_.clear();
    rects_video_quality_.clear();
    rects_video_codec_.clear();
    rects_img_format_.clear();
    rect_video_cursor_tog_ = {};
    rect_video_dir_choose_ = {};
    rect_video_dir_reset_ = {};
    rect_img_quality_slider_ = {};
    rect_img_cursor_tog_ = {};
    rect_img_autocopy_tog_ = {};
    rect_img_dir_choose_ = {};
    rect_img_dir_reset_ = {};

    const auto cap = services::ConfigService::instance().get().capture;
    const int display_hz = detect_display_hz();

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

    auto draw_seg_header = [&](float ry, const std::string& title, const std::string& hint) {
        const float tfsz = 13.0f * u;
        const float hfsz = 11.5f * u;
        if (rtl) {
            float tw = i18n::utf8_text_width(title, tfsz);
            canvas.draw_text(cx + avail_w - 16.0f * u - tw, ry + 21.0f * u, title, title_p, tfsz, "sans");
            canvas.draw_text(ix, ry + 21.0f * u, hint, sub_p, hfsz, "sans");
        } else {
            canvas.draw_text(ix, ry + 21.0f * u, title, title_p, tfsz, "sans");
            float hw = i18n::utf8_text_width(hint, hfsz);
            canvas.draw_text(cx + avail_w - 16.0f * u - hw, ry + 21.0f * u, hint, sub_p, hfsz, "sans");
        }
    };

    auto draw_folder_row = [&](float ry, float row_dir_h, const std::string& title, const std::string& disp,
                               bool has_custom, nisaba::Rect& out_choose, nisaba::Rect& out_reset) {
        const std::string choose_lbl = i18n::tr("common.choose");
        const std::string reset_lbl = i18n::tr("common.reset");
        if (rtl) {
            float tw = i18n::utf8_text_width(title, 13.0f * u);
            float dw = i18n::utf8_text_width(disp, 11.5f * u);
            canvas.draw_text(cx + avail_w - 16.0f * u - tw, ry + 22.0f * u, title, title_p, 13.0f * u, "sans");
            canvas.draw_text(cx + avail_w - 16.0f * u - dw, ry + 40.0f * u, disp, sub_p, 11.5f * u, "sans");
        } else {
            canvas.draw_text(ix, ry + 22.0f * u, title, title_p, 13.0f * u, "sans");
            canvas.draw_text(ix, ry + 40.0f * u, disp, sub_p, 11.5f * u, "sans");
        }

        const float btn_h = 28.0f * u;
        const float btn_y = ry + (row_dir_h - btn_h) * 0.5f;
        const float choose_w = std::max(88.0f * u, i18n::utf8_text_width(choose_lbl, 12.2f * u) + 20.0f * u);
        if (rtl) {
            out_choose = *nisaba::Rect::from_xywh(cx + 16.0f * u, btn_y, choose_w, btn_h);
        } else {
            out_choose = *nisaba::Rect::from_xywh(cx + avail_w - 16.0f * u - choose_w, btn_y, choose_w, btn_h);
        }
        vaxp::draw_button(canvas, out_choose, choose_lbl,
                           rect_hit(out_choose, mouse_x_, mouse_y_), false, pal, u);

        if (has_custom) {
            const float reset_w = std::max(60.0f * u, i18n::utf8_text_width(reset_lbl, 12.2f * u) + 18.0f * u);
            const float rx = rtl
                ? (out_choose.right() + 8.0f * u)
                : (out_choose.left() - 8.0f * u - reset_w);
            out_reset = *nisaba::Rect::from_xywh(rx, btn_y, reset_w, btn_h);
            vaxp::draw_button(canvas, out_reset, reset_lbl,
                               rect_hit(out_reset, mouse_x_, mouse_y_), false, pal, u);
        }
    };

    // -------------------------------------------------------------
    // 1. VAXP Hero Card
    // -------------------------------------------------------------
    {
        const float hero_h = 64.0f * u;
        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, hero_h), pal, u);

        const float badge_sz = 36.0f * u;
        const float bx = rtl ? (cx + avail_w - 16.0f * u - badge_sz) : (cx + 16.0f * u);
        const float by = cy + (hero_h - badge_sz) * 0.5f;
        vaxp::draw_icon_badge(canvas, bx, by, badge_sz,
                               nisaba::Color::from_rgba8(0xF1, 0x68, 0x84, 255), u);
        VectorIcons::draw_camera(canvas, bx + badge_sz * 0.5f, by + badge_sz * 0.5f,
                                 10.5f * u, nisaba::Color::WHITE);

        const std::string hero_title = i18n::tr("capture.hero_title");
        const std::string hz_str = std::to_string(display_hz);
        const std::string sub = (cap.video_fps == 0)
            ? i18n::tr_fmt("capture.hero_sub_auto", {hz_str})
            : i18n::tr_fmt("capture.hero_sub_cap", {hz_str, std::to_string(cap.video_fps)});

        if (rtl) {
            float tx_anchor = bx - 14.0f * u;
            canvas.draw_text(tx_anchor - i18n::utf8_text_width(hero_title, 13.5f * u), cy + 28.0f * u,
                             hero_title, title_p, 13.5f * u, "sans");
            canvas.draw_text(tx_anchor - i18n::utf8_text_width(sub, 11.5f * u), cy + 46.0f * u,
                             sub, sub_p, 11.5f * u, "sans");
        } else {
            canvas.draw_text(bx + badge_sz + 14.0f * u, cy + 28.0f * u,
                             hero_title, title_p, 13.5f * u, "sans");
            canvas.draw_text(bx + badge_sz + 14.0f * u, cy + 46.0f * u, sub, sub_p, 11.5f * u, "sans");
        }
        cy += hero_h + 24.0f * u;
    }

    // -------------------------------------------------------------
    // 2. Screen Recording (Video) Settings
    // -------------------------------------------------------------
    cy += vaxp::draw_section_header(canvas, cx, cy, i18n::tr("capture.sec_recording"), pal, u, avail_w);
    {
        const float row_seg_h = 68.0f * u;
        const float row_tog_h = 44.0f * u;
        const float row_dir_h = 56.0f * u;
        const float box_h = row_seg_h * 3.0f + row_tog_h + row_dir_h;
        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, box_h), pal, u);

        float ry = cy;

        // 2a. Frame Rate
        {
            std::string fps_hint = (cap.video_fps == 0)
                                       ? i18n::tr_fmt("capture.fps_auto_desc", {std::to_string(display_hz)})
                                       : i18n::tr_fmt("capture.fps_cap_desc", {std::to_string(cap.video_fps)});
            draw_seg_header(ry, i18n::tr("capture.frame_rate"), fps_hint);

            struct FpsOpt { int val; std::string label; };
            std::vector<FpsOpt> opts = {
                {0,   i18n::tr_fmt("capture.fps_auto_btn", {std::to_string(display_hz)})},
                {24,  "24"},
                {30,  "30"},
                {48,  "48"},
                {60,  "60"},
                {90,  "90"},
                {120, "120"},
            };

            const float tray_x = ix;
            const float tray_y = ry + 30.0f * u;
            const float tray_w = avail_w - 32.0f * u;
            const float tray_h = 30.0f * u;
            const float pad = 2.0f * u;
            const float auto_w = tray_w * 0.25f;
            const float rest_w = (tray_w - auto_w - pad * 2.0f) / static_cast<float>(opts.size() - 1);
            std::vector<nisaba::Rect> frects;
            std::vector<std::string> flabels;
            int sel_f = -1;
            float sx = tray_x + pad;
            for (size_t i = 0; i < opts.size(); ++i) {
                float sw = (i == 0) ? (auto_w - pad) : rest_w;
                auto r = *nisaba::Rect::from_xywh(sx, tray_y + pad, sw, tray_h - pad * 2.0f);
                frects.push_back(r);
                flabels.push_back(opts[i].label);
                if (cap.video_fps == opts[i].val) sel_f = static_cast<int>(i);
                rects_video_fps_.emplace_back(opts[i].val, r);
                sx += sw;
            }
            vaxp::draw_segmented_control_rects(
                canvas, *nisaba::Rect::from_xywh(tray_x, tray_y, tray_w, tray_h),
                frects, flabels, sel_f, mouse_x_, mouse_y_, pal, u, "seg:capture:video_fps", false);

            ry += row_seg_h;
            vaxp::draw_row_divider(canvas, cx, avail_w, ry, pal, u);
        }

        // 2b. Video Quality
        {
            const char* q_key = "capture.vq_high";
            if (cap.video_quality == "ultra") q_key = "capture.vq_ultra";
            else if (cap.video_quality == "medium") q_key = "capture.vq_med";
            else if (cap.video_quality == "low") q_key = "capture.vq_low";
            draw_seg_header(ry, i18n::tr("capture.video_quality"), i18n::tr(q_key));

            const std::pair<std::string, std::string> q_opts[] = {
                {"low",    i18n::tr("capture.q_low")},
                {"medium", i18n::tr("capture.q_med")},
                {"high",   i18n::tr("capture.q_high")},
                {"ultra",  i18n::tr("capture.q_ultra")},
            };
            const float tray_x = ix;
            const float tray_y = ry + 30.0f * u;
            const float tray_w = avail_w - 32.0f * u;
            const float tray_h = 30.0f * u;
            std::vector<std::string> qlabels;
            int sel_q = -1;
            for (int i = 0; i < 4; ++i) {
                qlabels.push_back(q_opts[i].second);
                if (cap.video_quality == q_opts[i].first) sel_q = i;
            }
            auto qrects = vaxp::draw_segmented_control(
                canvas, *nisaba::Rect::from_xywh(tray_x, tray_y, tray_w, tray_h),
                qlabels, sel_q, mouse_x_, mouse_y_, pal, u, "seg:capture:video_quality", false);
            for (int i = 0; i < 4 && i < static_cast<int>(qrects.size()); ++i) {
                rects_video_quality_.emplace_back(q_opts[i].first, qrects[i]);
            }

            ry += row_seg_h;
            vaxp::draw_row_divider(canvas, cx, avail_w, ry, pal, u);
        }

        // 2c. Hardware Codec Preference
        {
            const char* c_key = "capture.codec_auto_desc";
            if (cap.video_codec == "hevc") c_key = "capture.codec_hevc_desc";
            else if (cap.video_codec == "h264") c_key = "capture.codec_h264_desc";
            else if (cap.video_codec == "av1") c_key = "capture.codec_av1_desc";
            draw_seg_header(ry, i18n::tr("capture.hw_codec"), i18n::tr(c_key));

            const std::pair<std::string, std::string> c_opts[] = {
                {"auto", i18n::tr("common.auto")},
                {"hevc", "HEVC"},
                {"h264", "H.264"},
                {"av1",  "AV1"},
            };
            const float tray_x = ix;
            const float tray_y = ry + 30.0f * u;
            const float tray_w = avail_w - 32.0f * u;
            const float tray_h = 30.0f * u;
            std::vector<std::string> clabels;
            int sel_c = -1;
            for (int i = 0; i < 4; ++i) {
                clabels.push_back(c_opts[i].second);
                if (cap.video_codec == c_opts[i].first) sel_c = i;
            }
            auto crects = vaxp::draw_segmented_control(
                canvas, *nisaba::Rect::from_xywh(tray_x, tray_y, tray_w, tray_h),
                clabels, sel_c, mouse_x_, mouse_y_, pal, u, "seg:capture:video_codec", false);
            for (int i = 0; i < 4 && i < static_cast<int>(crects.size()); ++i) {
                rects_video_codec_.emplace_back(c_opts[i].first, crects[i]);
            }

            ry += row_seg_h;
            vaxp::draw_row_divider(canvas, cx, avail_w, ry, pal, u);
        }

        // 2d. Show Cursor in Video
        rect_video_cursor_tog_ = vaxp::draw_inline_toggle_row(
            canvas, cx, avail_w, ry, row_tog_h, i18n::tr("capture.show_cursor"), cap.video_cursor, pal, u, true);
        ry += row_tog_h;

        // 2e. Video Save Folder
        draw_folder_row(ry, row_dir_h, i18n::tr("capture.save_rec_to"),
                        format_display_path(cap.video_dir, "Videos/Recordings"),
                        !cap.video_dir.empty(), rect_video_dir_choose_, rect_video_dir_reset_);

        cy += box_h + 24.0f * u;
    }

    // -------------------------------------------------------------
    // 3. Screenshots (Image) Settings
    // -------------------------------------------------------------
    cy += vaxp::draw_section_header(canvas, cx, cy, i18n::tr("capture.sec_screenshots"), pal, u, avail_w);
    {
        const float row_seg_h = 68.0f * u;
        const float row_sl_h = 48.0f * u;
        const float row_tog_h = 44.0f * u;
        const float row_dir_h = 56.0f * u;
        const float box_h = row_seg_h + row_sl_h + row_tog_h * 2.0f + row_dir_h;
        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, box_h), pal, u);

        float ry = cy;

        // 3a. Image Format (PNG / JPG / WebP)
        {
            const char* f_key = "capture.fmt_png_desc";
            if (cap.screenshot_format == "jpg") f_key = "capture.fmt_jpg_desc";
            else if (cap.screenshot_format == "webp") f_key = (cap.screenshot_quality >= 100) ? "capture.fmt_webp_lossless" : "capture.fmt_webp_modern";
            draw_seg_header(ry, i18n::tr("capture.img_format"), i18n::tr(f_key));

            const std::pair<std::string, std::string> f_opts[] = {
                {"png",  "PNG"},
                {"jpg",  "JPG"},
                {"webp", "WebP"},
            };
            const float tray_x = ix;
            const float tray_y = ry + 30.0f * u;
            const float tray_w = avail_w - 32.0f * u;
            const float tray_h = 30.0f * u;
            std::vector<std::string> flabels;
            int sel_f = -1;
            for (int i = 0; i < 3; ++i) {
                flabels.push_back(f_opts[i].second);
                if (cap.screenshot_format == f_opts[i].first) sel_f = i;
            }
            auto frects = vaxp::draw_segmented_control(
                canvas, *nisaba::Rect::from_xywh(tray_x, tray_y, tray_w, tray_h),
                flabels, sel_f, mouse_x_, mouse_y_, pal, u, "seg:capture:img_format", false);
            for (int i = 0; i < 3 && i < static_cast<int>(frects.size()); ++i) {
                rects_img_format_.emplace_back(f_opts[i].first, frects[i]);
            }

            ry += row_seg_h;
            vaxp::draw_row_divider(canvas, cx, avail_w, ry, pal, u);
        }

        // 3b. Image Quality Slider (50% .. 100% for JPG/WebP)
        {
            float prog = static_cast<float>(std::clamp(cap.screenshot_quality, 50, 100) - 50) / 50.0f;
            std::string val_str = (cap.screenshot_format == "png")
                                      ? i18n::tr("capture.lossless")
                                      : (std::to_string(cap.screenshot_quality) + "%");
            rect_img_quality_slider_ = vaxp::draw_inline_slider_row(
                canvas, cx, avail_w, ry, row_sl_h, i18n::tr("capture.img_quality"), val_str, prog, pal, u, true, 0.38f);
            ry += row_sl_h;
        }

        // 3c. Show Cursor in Screenshots
        rect_img_cursor_tog_ = vaxp::draw_inline_toggle_row(
            canvas, cx, avail_w, ry, row_tog_h, i18n::tr("capture.show_cursor"), cap.screenshot_cursor, pal, u, true);
        ry += row_tog_h;

        // 3d. Auto-Copy to Clipboard
        rect_img_autocopy_tog_ = vaxp::draw_inline_toggle_row(
            canvas, cx, avail_w, ry, row_tog_h, i18n::tr("capture.copy_clip_auto"), cap.screenshot_auto_copy, pal, u, true);
        ry += row_tog_h;

        // 3e. Screenshots Save Folder
        draw_folder_row(ry, row_dir_h, i18n::tr("capture.save_ss_to"),
                        format_display_path(cap.screenshot_dir, "Pictures/Screenshots"),
                        !cap.screenshot_dir.empty(), rect_img_dir_choose_, rect_img_dir_reset_);

        cy += box_h + 12.0f * u;
    }

    cy += vaxp::draw_footnote(canvas, cx, cy, i18n::tr("capture.footnote"), pal, u, avail_w);

    const float total_h = (cy - start_y) + 28.0f * u;
    max_scroll_y_ = std::max(0.0f, total_h - content_rect.height());
    target_scroll_y_ = std::clamp(target_scroll_y_, 0.0f, max_scroll_y_);
    if (max_scroll_y_ > 1.0f) {
        vaxp::draw_scrollbar(canvas, content_rect, scroll_y_, max_scroll_y_, total_h, pal, u);
    }
}

bool CaptureView::handle_pointer_down(float x, float y) {
    mouse_x_ = x;
    mouse_y_ = y;
    auto& cfg_svc = services::ConfigService::instance();
    const auto cap = cfg_svc.get().capture;

    for (const auto& [fps, r] : rects_video_fps_) {
        if (rect_hit(r, x, y)) {
            cfg_svc.set_capture_video_fps(fps);
            return true;
        }
    }
    for (const auto& [q, r] : rects_video_quality_) {
        if (rect_hit(r, x, y)) {
            cfg_svc.set_capture_video_quality(q);
            return true;
        }
    }
    for (const auto& [c, r] : rects_video_codec_) {
        if (rect_hit(r, x, y)) {
            cfg_svc.set_capture_video_codec(c);
            return true;
        }
    }
    if (rect_hit(rect_video_cursor_tog_, x, y)) {
        cfg_svc.set_capture_video_cursor(!cap.video_cursor);
        return true;
    }
    if (rect_hit(rect_video_dir_choose_, x, y)) {
        launch_folder_picker(true, cap.video_dir);
        return true;
    }
    if (rect_hit(rect_video_dir_reset_, x, y)) {
        cfg_svc.set_capture_video_dir("");
        return true;
    }

    for (const auto& [fmt, r] : rects_img_format_) {
        if (rect_hit(r, x, y)) {
            cfg_svc.set_capture_screenshot_format(fmt);
            return true;
        }
    }
    if (rect_hit(rect_img_quality_slider_, x, y)) {
        dragging_img_quality_ = true;
        apply_img_quality_from_x(x);
        return true;
    }
    if (rect_hit(rect_img_cursor_tog_, x, y)) {
        cfg_svc.set_capture_screenshot_cursor(!cap.screenshot_cursor);
        return true;
    }
    if (rect_hit(rect_img_autocopy_tog_, x, y)) {
        cfg_svc.set_capture_screenshot_auto_copy(!cap.screenshot_auto_copy);
        return true;
    }
    if (rect_hit(rect_img_dir_choose_, x, y)) {
        launch_folder_picker(false, cap.screenshot_dir);
        return true;
    }
    if (rect_hit(rect_img_dir_reset_, x, y)) {
        cfg_svc.set_capture_screenshot_dir("");
        return true;
    }

    return false;
}

void CaptureView::handle_pointer_move(float x, float y) {
    mouse_x_ = x;
    mouse_y_ = y;
    if (dragging_img_quality_) {
        apply_img_quality_from_x(x);
    }
}

void CaptureView::handle_pointer_up(float /*x*/, float /*y*/) {
    dragging_img_quality_ = false;
}

} // namespace settings

