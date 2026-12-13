#include "settings/views/system_view.hpp"
#include "settings/i18n.hpp"
#include "settings/vaxp_ui.hpp"
#include "settings/vector_icons.hpp"
#include "nisaba/canvas/paint.hpp"
#include <algorithm>

namespace settings {

SystemView::SystemView() {
    details_ = services::SystemService::instance().get_details();
}

void SystemView::update(float dt) {
    scroll_y_ += (target_scroll_y_ - scroll_y_) * std::min(1.0f, dt * 15.0f);
}

std::string SystemView::get_status_badge() const {
    if (!details_.distribution.empty()) {
        auto pos = details_.distribution.find(' ');
        if (pos != std::string::npos && pos + 1 < details_.distribution.length()) {
            return details_.distribution.substr(pos + 1);
        }
        return details_.distribution;
    }
    return "0.1.0";
}

bool SystemView::handle_scroll(float /*x*/, float /*y*/, float dy) {
    target_scroll_y_ = std::clamp(target_scroll_y_ - dy * 45.0f, 0.0f, max_scroll_y_);
    return true;
}

bool SystemView::handle_pointer_down(float /*x*/, float /*y*/) {
    return false;
}

void SystemView::render(nisaba::gpu::GpuCanvas& canvas, const nisaba::Rect& content_rect, const Palette& pal, const UnitScale& scale) {
    row_rects_.clear();
    hovered_row_ = -1;
    details_ = services::SystemService::instance().get_details();

    const float u = scale.u;
    const bool rtl = i18n::is_rtl();
    auto col = vaxp::compute_column(content_rect, u);
    const float cx = col.x;
    const float avail_w = col.w;
    const float start_y = content_rect.top() + 12.0f * u - scroll_y_;
    float cy = start_y;

    nisaba::Paint title_p(pal.ink);
    nisaba::Paint sub_p(pal.faint);

    // 1. VAXP About Brand Hero
    {
        vaxp::draw_mac_display_illustration(canvas, cx + avail_w * 0.5f, cy + 44.0f * u, 118.0f * u, 76.0f * u, false, pal, u);

        std::string hero_name = !details_.computer_model.empty() ? details_.computer_model : details_.distribution;
        float hw = i18n::utf8_text_width(hero_name, 18.0f * u);
        canvas.draw_text(cx + std::max(0.0f, (avail_w - hw) * 0.5f), cy + 102.0f * u, hero_name, title_p, 18.0f * u, "sans");

        std::string hero_sub = details_.distribution + "  •  " + details_.desktop_environment;
        float sw = i18n::utf8_text_width(hero_sub, 11.8f * u);
        canvas.draw_text(cx + std::max(0.0f, (avail_w - sw) * 0.5f), cy + 122.0f * u, hero_sub, sub_p, 11.8f * u, "sans");

        cy += 142.0f * u;
    }

    // 2. SYSTEM INFORMATION VAXP InfoRow Card
    cy += vaxp::draw_section_header(canvas, cx, cy, i18n::tr("about.sec_system"), pal, u, avail_w);
    {
        struct InfoRow { std::string label; std::string value; };
        std::vector<InfoRow> sys_rows = {
            {i18n::tr("about.distribution"),   details_.distribution},
            {i18n::tr("about.desktop_env"),    details_.desktop_environment},
            {i18n::tr("about.kernel_version"), details_.kernel_version},
            {i18n::tr("about.os_type"),        details_.os_type},
            {i18n::tr("about.computer_model"), details_.computer_model},
            {i18n::tr("about.shell"),          details_.shell}
        };

        const float row_h = 44.0f * u;
        const float card_h = static_cast<float>(sys_rows.size()) * row_h;
        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, card_h), pal, u);

        float r_y = cy;
        for (size_t i = 0; i < sys_rows.size(); ++i) {
            auto r_rect = *nisaba::Rect::from_xywh(cx, r_y, avail_w, row_h);
            row_rects_.push_back(r_rect);
            if (rect_contains(r_rect, mouse_x_, mouse_y_)) {
                hovered_row_ = static_cast<int>(i);
            }

            float ty = r_y + row_h * 0.5f + 4.5f * u;
            if (rtl) {
                float lw = i18n::utf8_text_width(sys_rows[i].label, 13.0f * u);
                canvas.draw_text(cx + avail_w - 16.0f * u - lw, ty, sys_rows[i].label, title_p, 13.0f * u, "sans");
                canvas.draw_text(cx + 16.0f * u, ty, sys_rows[i].value, sub_p, 12.5f * u, "sans");
            } else {
                canvas.draw_text(cx + 16.0f * u, ty, sys_rows[i].label, title_p, 13.0f * u, "sans");
                float val_w = i18n::utf8_text_width(sys_rows[i].value, 12.5f * u);
                float vx = cx + avail_w - 16.0f * u - val_w;
                canvas.draw_text(std::max(cx + 200.0f * u, vx), ty, sys_rows[i].value, sub_p, 12.5f * u, "sans");
            }

            if (i + 1 < sys_rows.size()) {
                vaxp::draw_row_divider(canvas, cx, avail_w, r_y + row_h, pal, u);
            }
            r_y += row_h;
        }
        cy += card_h + 24.0f * u;
    }

    // 3. HARDWARE VAXP InfoRow Card
    cy += vaxp::draw_section_header(canvas, cx, cy, i18n::tr("about.sec_hardware"), pal, u, avail_w);
    {
        const float row_h = 44.0f * u;
        size_t gpu_count = std::max(size_t{1}, details_.graphics_adapters.size());
        float gpu_row_h = std::max(row_h, static_cast<float>(gpu_count) * 20.0f * u + 20.0f * u);
        float card2_h = row_h * 2.0f + gpu_row_h;
        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, card2_h), pal, u);

        float r_y = cy;
        auto draw_hw_row = [&](const std::string& lbl, const std::string& val) {
            float ty = r_y + row_h * 0.5f + 4.5f * u;
            if (rtl) {
                float lw = i18n::utf8_text_width(lbl, 13.0f * u);
                canvas.draw_text(cx + avail_w - 16.0f * u - lw, ty, lbl, title_p, 13.0f * u, "sans");
                canvas.draw_text(cx + 16.0f * u, ty, val, sub_p, 12.5f * u, "sans");
            } else {
                canvas.draw_text(cx + 16.0f * u, ty, lbl, title_p, 13.0f * u, "sans");
                float rw = i18n::utf8_text_width(val, 12.5f * u);
                canvas.draw_text(std::max(cx + 200.0f * u, cx + avail_w - 16.0f * u - rw), ty, val, sub_p, 12.5f * u, "sans");
            }
            r_y += row_h;
            vaxp::draw_row_divider(canvas, cx, avail_w, r_y, pal, u);
        };

        // Memory
        draw_hw_row(i18n::tr("about.memory"), details_.total_ram);
        // Storage
        draw_hw_row(i18n::tr("about.storage"), details_.total_disk_space);

        // Graphics
        std::string gfx_lbl = i18n::tr("about.graphics");
        if (rtl) {
            float lw = i18n::utf8_text_width(gfx_lbl, 13.0f * u);
            canvas.draw_text(cx + avail_w - 16.0f * u - lw, r_y + 26.5f * u, gfx_lbl, title_p, 13.0f * u, "sans");
            float line_y = r_y + 26.5f * u;
            for (const auto& gpu : details_.graphics_adapters) {
                canvas.draw_text(cx + 16.0f * u, line_y, gpu, sub_p, 12.2f * u, "sans");
                line_y += 20.0f * u;
            }
        } else {
            canvas.draw_text(cx + 16.0f * u, r_y + 26.5f * u, gfx_lbl, title_p, 13.0f * u, "sans");
            float line_y = r_y + 26.5f * u;
            for (const auto& gpu : details_.graphics_adapters) {
                float gw = i18n::utf8_text_width(gpu, 12.2f * u);
                canvas.draw_text(std::max(cx + 160.0f * u, cx + avail_w - 16.0f * u - gw), line_y, gpu, sub_p, 12.2f * u, "sans");
                line_y += 20.0f * u;
            }
        }
        cy += card2_h + 24.0f * u;
    }

    float total_content_h = cy - start_y;
    max_scroll_y_ = std::max(0.0f, total_content_h - content_rect.height() + 24.0f * u);
    vaxp::draw_scrollbar(canvas, content_rect, scroll_y_, max_scroll_y_, total_content_h, pal, u);
}

} // namespace settings
