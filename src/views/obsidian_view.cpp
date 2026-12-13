#include "settings/views/obsidian_view.hpp"
#include "settings/i18n.hpp"
#include "settings/vaxp_ui.hpp"
#include "settings/services/config_service.hpp"
#include "settings/vector_icons.hpp"
#include "nisaba/canvas/paint.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace settings {

namespace {

struct LauncherStyleOpt {
    const char* id;
    const char* key;
    int category; // 0: Fullscreen, 1: Spotlight, 2: Popover, 3: Blades
};

constexpr LauncherStyleOpt kLauncherStyles[] = {
    // 0: Fullscreen (5)
    {"fullscreen_classic",   "appearance.st_classic",      0},
    {"fullscreen_hub",       "appearance.st_hub",          0},
    {"fullscreen_bento",     "appearance.st_bento",        0},
    {"fullscreen_compact",   "appearance.st_compact",      0},
    {"fullscreen_editorial", "appearance.st_editorial",    0},
    // 1: Spotlight & Rofi (4)
    {"spotlight_command",    "appearance.st_spotlight",    1},
    {"rofi_banner",          "appearance.st_rofi_banner",  1},
    {"rofi_sidebar",         "appearance.st_rofi_sidebar", 1},
    {"raycast_split",        "appearance.st_raycast",      1},
    // 2: Popover & Start (4)
    {"start_menu_center",    "appearance.st_start_center", 2},
    {"start_menu_left",      "appearance.st_start_left",   2},
    {"floating_pill_grid",   "appearance.st_pill_grid",    2},
    {"minimal_list_card",    "appearance.st_minimal",      2},
    // 3: Blades & Rice (4)
    {"blade_left",           "appearance.st_blade_left",   3},
    {"blade_right",          "appearance.st_blade_right",  3},
    {"top_ribbon",           "appearance.st_top_ribbon",   3},
    {"cyber_terminal",       "appearance.st_cyber",        3},
};

int category_for_launcher_style(std::string_view id) noexcept {
    for (const auto& s : kLauncherStyles) {
        if (id == s.id) return s.category;
    }
    return 0;
}

struct LockStyleOpt {
    const char* id;
    const char* key;
};

constexpr LockStyleOpt kLockStyles[] = {
    {"classic_glass",    "appearance.lock_classic"},
    {"editorial_poster", "appearance.lock_editorial"},
    {"zen_analog",       "appearance.lock_analog"},
    {"bento_dashboard",  "appearance.lock_bento"},
    {"sidebar_blade",    "appearance.lock_blade"},
    {"vinyl_stage",      "appearance.lock_vinyl"},
    {"split_horizon",    "appearance.lock_split"},
    {"cyber_hud",        "appearance.lock_cyber"},
    {"orbit_singularity","appearance.lock_orbit"},
    {"vault_dial",       "appearance.lock_vault"},
};

constexpr LockStyleOpt kWallpaperStyles[] = {
    {"classic_drawer",    "appearance.wp_classic"},
    {"hexagons",          "appearance.wp_hexagons"},
    {"cinema_stage",      "appearance.wp_cinema"},
    {"coverflow_deck",    "appearance.wp_coverflow"},
    {"bento_atelier",     "appearance.wp_bento"},
    {"filmstrip_ribbon",  "appearance.wp_filmstrip"},
    {"spotlight_gallery", "appearance.wp_spotlight"},
    {"sidebar_studio",    "appearance.wp_sidebar"},
    {"minimal_dock",      "appearance.wp_minimal"},
};

struct StyleGridMetrics {
    float tile_w;
    float tile_h;
    float cell_h;
    float row_gap;
    float inner_pad_x;
    float grid_pad_top;
    float grid_pad_bot;
    float inner_w;
    int cols;
    int rows;
    float col_gap;
    float grid_h;
};

StyleGridMetrics compute_style_grid_metrics(float avail_w, int item_count, float u) noexcept {
    const float tile_w = 108.0f * u;
    const float tile_h = 76.0f * u;
    const float label_h = 24.0f * u;
    const float cell_h = tile_h + label_h;
    const float row_gap = 14.0f * u;
    const float inner_pad_x = 16.0f * u;
    const float grid_pad_top = 14.0f * u;
    const float grid_pad_bot = 14.0f * u;
    const float inner_w = std::max(tile_w, avail_w - inner_pad_x * 2.0f);
    const float min_gap = 8.0f * u;

    // Fit as many tiles per row as the available card width allows instead of capping at 4.
    const int cols = std::max(1, static_cast<int>(std::floor((inner_w + min_gap + 1e-3f) / (tile_w + min_gap))));
    const int rows = std::max(1, (item_count + cols - 1) / cols);

    const float col_gap = (cols > 1)
        ? std::min(24.0f * u, std::max(min_gap, (inner_w - tile_w * static_cast<float>(cols)) / static_cast<float>(cols - 1)))
        : 0.0f;

    const float grid_h = grid_pad_top + static_cast<float>(rows) * cell_h +
                         static_cast<float>(rows - 1) * row_gap + grid_pad_bot;

    return {tile_w, tile_h, cell_h, row_gap, inner_pad_x, grid_pad_top, grid_pad_bot,
            inner_w, cols, rows, col_gap, grid_h};
}

template <typename Item, typename DrawTileFn>
void draw_style_tile_grid(
    const StyleGridMetrics& gm,
    float cx, float avail_w, float gy0,
    const Item* items, int count,
    const std::string& current_id,
    bool rtl, float mouse_x, float mouse_y,
    std::vector<std::pair<nisaba::Rect, std::string>>& hit_rects,
    DrawTileFn&& draw_tile)
{
    const float tx0 = cx + gm.inner_pad_x;
    const float ty0 = gy0 + gm.grid_pad_top;

    for (int idx = 0; idx < count; ++idx) {
        const auto& opt = items[idx];
        const int c = idx % gm.cols;
        const int r = idx / gm.cols;
        const float tx = rtl
            ? (cx + avail_w - gm.inner_pad_x - gm.tile_w - static_cast<float>(c) * (gm.tile_w + gm.col_gap))
            : (tx0 + static_cast<float>(c) * (gm.tile_w + gm.col_gap));
        const float ty = ty0 + static_cast<float>(r) * (gm.cell_h + gm.row_gap);
        auto hit_r = *nisaba::Rect::from_xywh(tx, ty, gm.tile_w, gm.cell_h);
        hit_rects.push_back({hit_r, opt.id});

        const bool sel = (current_id == opt.id);
        const bool hov = rect_contains(hit_r, mouse_x, mouse_y);
        draw_tile(tx, ty, gm.tile_w, gm.tile_h, opt.id, i18n::tr(opt.key), sel, hov);
    }
}

} // namespace

ObsidianView::ObsidianView() {
    sync_from_config();
}

void ObsidianView::sync_from_config() {
    auto cfg = services::ConfigService::instance().get();
    bar_style_ = cfg.appearance.bar_style.empty() ? "frame" : cfg.appearance.bar_style;
    if (!cfg.appearance.theme.empty()) {
        if (cfg.appearance.theme == "glass") theme_mode_ = "dark";
        else if (cfg.appearance.theme == "retro") theme_mode_ = "light";
        else theme_mode_ = cfg.appearance.theme;
    }
    std::string cfg_lstyle = cfg.appearance.launcher_style.empty() ? "fullscreen_classic" : cfg.appearance.launcher_style;
    if (!launcher_category_synced_ || cfg_lstyle != launcher_style_) {
        launcher_style_ = cfg_lstyle;
        launcher_category_ = category_for_launcher_style(launcher_style_);
        launcher_category_synced_ = true;
    }
    lock_style_ = cfg.appearance.lock_style.empty() ? "classic_glass" : cfg.appearance.lock_style;
    wallpaper_style_ = cfg.appearance.wallpaper_style.empty() ? "classic_drawer" : cfg.appearance.wallpaper_style;

    if (dragging_slider_ != 0) sliders_[0] = std::clamp(cfg.appearance.island_panel_opacity, 0.0f, 1.0f);
    if (dragging_slider_ != 1) sliders_[1] = std::clamp(cfg.appearance.island_capsule_opacity, 0.0f, 1.0f);
    if (dragging_slider_ != 2) sliders_[2] = std::clamp(cfg.appearance.island_window_opacity, 0.0f, 1.0f);
    if (dragging_slider_ != 3) sliders_[3] = std::clamp(cfg.appearance.island_dock_opacity, 0.0f, 1.0f);
    if (dragging_slider_ != 4) sliders_[4] = std::clamp(cfg.appearance.apps_opacity, 0.0f, 1.0f);
    if (dragging_slider_ != 5) sliders_[5] = std::clamp(cfg.appearance.launcher_blur_strength, 0.0f, 1.0f);
    if (dragging_slider_ != 6) sliders_[6] = std::clamp((cfg.dock.scale - 0.70f) / 0.70f, 0.0f, 1.0f);
    if (dragging_slider_ != 7) sliders_[7] = std::clamp((cfg.dock.icon_scale - 0.60f) / 0.75f, 0.0f, 1.0f);
    if (dragging_slider_ != 8) sliders_[8] = std::clamp(cfg.dock.hover_scale / 2.00f, 0.0f, 1.0f);

    dock_enabled_ = cfg.dock.enabled;
    dock_auto_hide_ = cfg.dock.auto_hide;
    dock_intelli_hide_ = cfg.dock.intelli_hide;
    dock_position_ = (cfg.dock.position == "left" || cfg.dock.position == "right") ? cfg.dock.position : "bottom";
    show_fraction_clock_ = cfg.widgets.show_fraction_clock;
    show_sysmon_ = cfg.widgets.show_sysmon;
    audio_visualizer_ = cfg.appearance.audio_visualizer;
    slideshow_enabled_ = cfg.wallpaper.slideshow;
    slideshow_interval_min_ = cfg.wallpaper.slideshow_interval_min;
    wallpaper_transition_ = cfg.wallpaper.transition.empty() ? "random" : cfg.wallpaper.transition;
    max_visible_notifications_ = std::clamp(cfg.notifications.max_visible, 1, 10);
}

void ObsidianView::update(float /*dt*/) {
    sync_from_config();
}

std::string ObsidianView::get_status_badge() const {
    if (bar_style_ == "island") return i18n::tr("appearance.layout_island");
    return i18n::tr("appearance.layout_frame");
}

void ObsidianView::render(nisaba::gpu::GpuCanvas& canvas, const nisaba::Rect& content_rect, const Palette& pal, const UnitScale& scale) {
    last_content_rect_ = content_rect;
    rects_bar_style_.clear();
    rects_theme_.clear();
    rects_launcher_cats_.clear();
    rects_launcher_styles_.clear();
    rects_lock_styles_.clear();
    rects_wallpaper_styles_.clear();
    rects_slideshow_intervals_.clear();
    rects_wp_transitions_.clear();
    rects_notif_max_.clear();

    const float u = scale.u;
    const bool rtl = i18n::is_rtl();
    auto col = vaxp::compute_column(content_rect, u);
    const float cx = col.x;
    const float avail_w = col.w;
    const float start_y = content_rect.top() + 12.0f * u; // metrics::pageTopMargin = 12
    float cy = start_y - scroll_y_;

    nisaba::Paint title_p(pal.ink);
    nisaba::Paint sub_p(pal.faint);
    const float row_h = 44.0f * u;    // metrics::rowHeight = 44
    const float sl_row_h = 48.0f * u; // metrics::controlRowHeight

    auto draw_row_label = [&](float row_y, float h, const std::string& text) {
        const float fsz = 13.0f * u;
        const float ty = row_y + h * 0.5f + 4.5f * u;
        if (rtl) {
            float tw = i18n::utf8_text_width(text, fsz);
            canvas.draw_text(cx + avail_w - 16.0f * u - tw, ty, text, title_p, fsz, "sans");
        } else {
            canvas.draw_text(cx + 16.0f * u, ty, text, title_p, fsz, "sans");
        }
    };

    // ── 1. Exact VAXP Appearance Card (3 108x76 Preview Tiles: Light / Dark / Auto) ──
    cy += vaxp::draw_section_header(canvas, cx, cy, i18n::tr("appearance.section_appearance"), pal, u, avail_w);
    {
        const float tile_card_h = 126.0f * u;
        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, tile_card_h), pal, u);

        struct ThemeOpt {
            std::string id;
            std::string label;
        };
        const ThemeOpt themes[] = {
            {"light", i18n::tr("appearance.theme_light")},
            {"dark",  i18n::tr("appearance.theme_dark")},
            {"live",  i18n::tr("appearance.theme_auto")}
        };

        const float th_w = 108.0f * u;
        const float th_h = 76.0f * u;
        const float th_gap = std::min(24.0f * u, std::max(8.0f * u, (avail_w - 32.0f * u - th_w * 3.0f) * 0.5f));
        const float tx0 = cx + 16.0f * u;
        const float th_y = cy + 14.0f * u;

        for (int i = 0; i < 3; ++i) {
            float tx = rtl
                ? (cx + avail_w - 16.0f * u - th_w - static_cast<float>(i) * (th_w + th_gap))
                : (tx0 + static_cast<float>(i) * (th_w + th_gap));
            auto hit_r = *nisaba::Rect::from_xywh(tx, th_y, th_w, th_h + 24.0f * u);
            rects_theme_.push_back({hit_r, themes[i].id});

            bool sel = (theme_mode_ == themes[i].id);
            bool hov = rect_contains(hit_r, mouse_x_, mouse_y_);
            vaxp::draw_vaxp_theme_tile(canvas, tx, th_y, th_w, th_h,
                                       themes[i].id, themes[i].label, sel, hov, pal, u);
        }

        cy += tile_card_h + 14.0f * u;
    }

    // Separate VAXP Card for Shell Layout (Frame / Island)
    {
        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, row_h), pal, u);
        draw_row_label(cy, row_h, i18n::tr("appearance.shell_layout"));
        struct ModeOpt { std::string id; std::string label; };
        const ModeOpt modes[] = {
            {"frame",  i18n::tr("appearance.layout_frame")},
            {"island", i18n::tr("appearance.layout_island")}
        };
        float tray_w = 176.0f * u, tray_h = 30.0f * u;
        float tray_x = rtl ? (cx + 16.0f * u) : (cx + avail_w - tray_w - 16.0f * u);
        float tray_y = cy + (row_h - tray_h) * 0.5f;
        int sel_mode = (bar_style_ == "island") ? 1 : 0;
        auto mrects = vaxp::draw_segmented_control(
            canvas, *nisaba::Rect::from_xywh(tray_x, tray_y, tray_w, tray_h),
            {modes[0].label, modes[1].label}, sel_mode, mouse_x_, mouse_y_, pal, u, "seg:obsidian:shell_layout");
        for (int i = 0; i < 2 && i < static_cast<int>(mrects.size()); ++i) {
            rects_bar_style_.push_back({mrects[i], modes[i].id});
        }
        cy += row_h + 24.0f * u; // metrics::sectionSpacing = 24
    }

    // ── 1b. Launcher Style (Native VAXP Segmented Category + Preview Tile Grid) ──
    cy += vaxp::draw_section_header(canvas, cx, cy, i18n::tr("appearance.section_launcher"), pal, u, avail_w);
    {
        std::vector<LauncherStyleOpt> cat_styles;
        for (const auto& s : kLauncherStyles) {
            if (s.category == launcher_category_) cat_styles.push_back(s);
        }

        const auto gm = compute_style_grid_metrics(avail_w, static_cast<int>(cat_styles.size()), u);
        const float card_h = row_h + gm.grid_h;

        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, card_h), pal, u);

        // Top row: Category label + VAXP Segmented Control
        draw_row_label(cy, row_h, i18n::tr("appearance.style_category"));
        {
            const float tray_w = std::min(296.0f * u, std::max(210.0f * u, avail_w - 150.0f * u));
            const float tray_h = 30.0f * u;
            const float tray_x = rtl ? (cx + 16.0f * u) : (cx + avail_w - tray_w - 16.0f * u);
            const float tray_y = cy + (row_h - tray_h) * 0.5f;
            auto crects = vaxp::draw_segmented_control(
                canvas, *nisaba::Rect::from_xywh(tray_x, tray_y, tray_w, tray_h),
                {i18n::tr("appearance.cat_fullscreen"), i18n::tr("appearance.cat_spotlight"),
                 i18n::tr("appearance.cat_popover"), i18n::tr("appearance.cat_blades")},
                launcher_category_, mouse_x_, mouse_y_, pal, u, "seg:obsidian:launcher_cat");
            for (int i = 0; i < static_cast<int>(crects.size()); ++i) {
                rects_launcher_cats_.push_back({crects[i], i});
            }
        }

        const float gy0 = cy + row_h;
        vaxp::draw_row_divider(canvas, cx, avail_w, gy0, pal, u);

        // Miniature VAXP wireframe preview tiles matching the Light / Dark / Auto cards
        draw_style_tile_grid(
            gm, cx, avail_w, gy0, cat_styles.data(), static_cast<int>(cat_styles.size()),
            launcher_style_, rtl, mouse_x_, mouse_y_, rects_launcher_styles_,
            [&](float tx, float ty, float tw, float th, const char* id, const std::string& lbl, bool sel, bool hov) {
                vaxp::draw_vaxp_launcher_tile(canvas, tx, ty, tw, th, id, lbl, sel, hov, pal, u);
            });

        cy += card_h + 24.0f * u;
    }

    // ── 1c. Lock Screen Style (Native VAXP Wireframe Preview Grid) ──
    cy += vaxp::draw_section_header(canvas, cx, cy, i18n::tr("appearance.section_lock_screen"), pal, u, avail_w);
    {
        constexpr int kLockCount = static_cast<int>(sizeof(kLockStyles) / sizeof(kLockStyles[0]));
        const auto gm = compute_style_grid_metrics(avail_w, kLockCount, u);

        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, gm.grid_h), pal, u);
        draw_style_tile_grid(
            gm, cx, avail_w, cy, kLockStyles, kLockCount,
            lock_style_, rtl, mouse_x_, mouse_y_, rects_lock_styles_,
            [&](float tx, float ty, float tw, float th, const char* id, const std::string& lbl, bool sel, bool hov) {
                vaxp::draw_vaxp_lock_tile(canvas, tx, ty, tw, th, id, lbl, sel, hov, pal, u);
            });

        cy += gm.grid_h + 24.0f * u;
    }

    // ── 1d. Wallpaper Picker Style (Native VAXP Wireframe Preview Grid) ──
    cy += vaxp::draw_section_header(canvas, cx, cy, i18n::tr("appearance.section_wallpaper_picker"), pal, u, avail_w);
    {
        constexpr int kWpCount = static_cast<int>(sizeof(kWallpaperStyles) / sizeof(kWallpaperStyles[0]));
        const auto gm = compute_style_grid_metrics(avail_w, kWpCount, u);

        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, gm.grid_h), pal, u);
        draw_style_tile_grid(
            gm, cx, avail_w, cy, kWallpaperStyles, kWpCount,
            wallpaper_style_, rtl, mouse_x_, mouse_y_, rects_wallpaper_styles_,
            [&](float tx, float ty, float tw, float th, const char* id, const std::string& lbl, bool sel, bool hov) {
                vaxp::draw_vaxp_wallpaper_tile(canvas, tx, ty, tw, th, id, lbl, sel, hov, pal, u);
            });

        cy += gm.grid_h + 24.0f * u;
    }

    // ── 2. Dock & Desktop (VAXP List Card) ─────────────────────────────
    cy += vaxp::draw_section_header(canvas, cx, cy, i18n::tr("appearance.section_dock"), pal, u, avail_w);
    {
        const float dock_h = 3.0f * sl_row_h + 4.0f * row_h;
        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, dock_h), pal, u);
        float dy = cy;

        float dscale = 0.70f + std::clamp(sliders_[6], 0.0f, 1.0f) * 0.70f;
        rects_sliders_[6] = vaxp::draw_inline_slider_row(canvas, cx, avail_w, dy, sl_row_h,
                                                          i18n::tr("appearance.dock_size"),
                                                          std::to_string(static_cast<int>(std::lround(dscale * 100.0f))) + "%",
                                                          sliders_[6], pal, u, true);
        dy += sl_row_h;

        float iscale = 0.60f + std::clamp(sliders_[7], 0.0f, 1.0f) * 0.75f;
        rects_sliders_[7] = vaxp::draw_inline_slider_row(canvas, cx, avail_w, dy, sl_row_h,
                                                          i18n::tr("appearance.dock_icon_size"),
                                                          std::to_string(static_cast<int>(std::lround(iscale * 100.0f))) + "%",
                                                          sliders_[7], pal, u, true);
        dy += sl_row_h;

        int hpct = static_cast<int>(std::lround(std::clamp(sliders_[8], 0.0f, 1.0f) * 200.0f));
        rects_sliders_[8] = vaxp::draw_inline_slider_row(canvas, cx, avail_w, dy, sl_row_h,
                                                          i18n::tr("appearance.dock_magnification"),
                                                          hpct == 0 ? i18n::tr("appearance.off") : (std::to_string(hpct) + "%"),
                                                          sliders_[8], pal, u, true);
        dy += sl_row_h;

        draw_row_label(dy, row_h, i18n::tr("appearance.dock_pos"));
        {
            rects_dock_positions_.clear();
            struct PosOpt { const char* id; std::string label; };
            const PosOpt opts[3] = {
                {"left",   i18n::tr("appearance.pos_left")},
                {"bottom", i18n::tr("appearance.pos_bottom")},
                {"right",  i18n::tr("appearance.pos_right")}
            };
            float tray_w = 216.0f * u, tray_h = 30.0f * u;
            float tray_x = rtl ? (cx + 16.0f * u) : (cx + avail_w - tray_w - 16.0f * u);
            float tray_y = dy + (row_h - tray_h) * 0.5f;
            int sel_pos = 1;
            for (int i = 0; i < 3; ++i) if (dock_position_ == opts[i].id) sel_pos = i;
            auto prects = vaxp::draw_segmented_control(
                canvas, *nisaba::Rect::from_xywh(tray_x, tray_y, tray_w, tray_h),
                {opts[0].label, opts[1].label, opts[2].label}, sel_pos, mouse_x_, mouse_y_, pal, u, "seg:obsidian:dock_pos");
            for (int i = 0; i < 3 && i < static_cast<int>(prects.size()); ++i) {
                rects_dock_positions_.emplace_back(prects[i], opts[i].id);
            }
        }
        dy += row_h;
        vaxp::draw_row_divider(canvas, cx, avail_w, dy, pal, u);

        rect_dock_enabled_ = vaxp::draw_inline_toggle_row(canvas, cx, avail_w, dy, row_h, i18n::tr("appearance.dock_show"), dock_enabled_, pal, u, true);
        dy += row_h;
        rect_dock_autohide_ = vaxp::draw_inline_toggle_row(canvas, cx, avail_w, dy, row_h, i18n::tr("appearance.dock_autohide"), dock_auto_hide_, pal, u, true);
        dy += row_h;
        rect_dock_intellihide_ = vaxp::draw_inline_toggle_row(canvas, cx, avail_w, dy, row_h, i18n::tr("appearance.dock_intellihide"), dock_intelli_hide_, pal, u, false);

        cy += dock_h + 24.0f * u;
    }

    // ── 3. Glass Opacity & Blur (VAXP List Card + Reset Button) ────────
    cy += vaxp::draw_section_header(canvas, cx, cy, i18n::tr("appearance.section_glass"), pal, u, avail_w);
    {
        const float top_h = 46.0f * u;
        const float op_card_h = top_h + 6.0f * sl_row_h;
        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, op_card_h), pal, u);

        draw_row_label(cy, top_h, i18n::tr("appearance.surface_transparency"));
        const std::string reset_lbl = i18n::tr("appearance.reset_defaults");
        const float reset_w = std::max(98.0f * u, i18n::utf8_text_width(reset_lbl, 12.2f * u) + 22.0f * u);
        const float reset_x = rtl ? (cx + 16.0f * u) : (cx + avail_w - reset_w - 16.0f * u);
        rect_reset_opacity_ = *nisaba::Rect::from_xywh(reset_x, cy + (top_h - 28.0f * u) * 0.5f, reset_w, 28.0f * u);
        vaxp::draw_button(canvas, rect_reset_opacity_, reset_lbl,
                           rect_contains(rect_reset_opacity_, mouse_x_, mouse_y_), false, pal, u);

        static const char* kSliderKeys[6] = {
            "appearance.op_panel",
            "appearance.op_capsule",
            "appearance.op_window",
            "appearance.op_dock",
            "appearance.op_apps",
            "appearance.op_blur"
        };

        float sy = cy + top_h;
        vaxp::draw_row_divider(canvas, cx, avail_w, sy, pal, u);
        for (int i = 0; i < 6; ++i) {
            int pct = static_cast<int>(std::round(sliders_[i] * 100.0f));
            rects_sliders_[i] = vaxp::draw_inline_slider_row(canvas, cx, avail_w, sy, sl_row_h,
                                                              i18n::tr(kSliderKeys[i]), std::to_string(pct) + "%",
                                                              sliders_[i], pal, u, i + 1 < 6);
            sy += sl_row_h;
        }
        cy += op_card_h + 24.0f * u;
    }

    // ── 4. Widgets & Wallpaper ─────────────────────────────────────────────
    cy += vaxp::draw_section_header(canvas, cx, cy, i18n::tr("appearance.section_widgets"), pal, u, avail_w);
    {
        struct WpTransOpt { const char* id; const char* key; };
        static constexpr WpTransOpt kWpTransitions[12] = {
            {"random", "appearance.tr_random"},
            {"fade",   "appearance.tr_fade"},
            {"grow",   "appearance.tr_grow"},
            {"wipe",   "appearance.tr_wipe"},
            {"wave",   "appearance.tr_wave"},
            {"outer",  "appearance.tr_outer"},
            {"zoom",   "appearance.tr_zoom"},
            {"slide",  "appearance.tr_slide"},
            {"sketch", "appearance.tr_sketch"},
            {"blinds", "appearance.tr_blinds"},
            {"mosaic", "appearance.tr_mosaic"},
            {"none",   "appearance.tr_none"},
        };
        const int tr_cols = (avail_w >= 460.0f * u) ? 4 : 3;
        const int tr_rows = (12 + tr_cols - 1) / tr_cols;
        const float tr_btn_h = 30.0f * u;
        const float tr_gap = 8.0f * u;
        const float tr_block_h = 32.0f * u + static_cast<float>(tr_rows) * tr_btn_h +
                                 static_cast<float>(tr_rows - 1) * tr_gap + 14.0f * u;

        const float card_h = 6.0f * row_h + tr_block_h;
        vaxp::draw_group_box(canvas, *nisaba::Rect::from_xywh(cx, cy, avail_w, card_h), pal, u);
        float wy = cy;

        rect_clock_widget_ = vaxp::draw_inline_toggle_row(canvas, cx, avail_w, wy, row_h, i18n::tr("appearance.widget_clock"), show_fraction_clock_, pal, u, true);
        wy += row_h;
        rect_sysmon_widget_ = vaxp::draw_inline_toggle_row(canvas, cx, avail_w, wy, row_h, i18n::tr("appearance.widget_sysmon"), show_sysmon_, pal, u, true);
        wy += row_h;
        rect_visualizer_ = vaxp::draw_inline_toggle_row(canvas, cx, avail_w, wy, row_h, i18n::tr("appearance.widget_visualizer"), audio_visualizer_, pal, u, true);
        wy += row_h;

        draw_row_label(wy, row_h, i18n::tr("appearance.max_notifications"));
        {
            static const int kNotifLimits[] = {2, 3, 4, 6, 8, 10};
            float tray_w = 224.0f * u, tray_h = 30.0f * u;
            float tray_x = rtl ? (cx + 16.0f * u) : (cx + avail_w - tray_w - 16.0f * u);
            float tray_y = wy + (row_h - tray_h) * 0.5f;
            std::vector<std::string> nlabels;
            int sel_n = -1;
            for (int i = 0; i < 6; ++i) {
                nlabels.push_back(std::to_string(kNotifLimits[i]));
                if (max_visible_notifications_ == kNotifLimits[i]) sel_n = i;
            }
            auto nrects = vaxp::draw_segmented_control(
                canvas, *nisaba::Rect::from_xywh(tray_x, tray_y, tray_w, tray_h),
                nlabels, sel_n, mouse_x_, mouse_y_, pal, u, "seg:obsidian:notif_max");
            for (int i = 0; i < 6 && i < static_cast<int>(nrects.size()); ++i) {
                rects_notif_max_.push_back({nrects[i], kNotifLimits[i]});
            }
        }
        wy += row_h;
        vaxp::draw_row_divider(canvas, cx, avail_w, wy, pal, u);

        rect_slideshow_toggle_ = vaxp::draw_inline_toggle_row(canvas, cx, avail_w, wy, row_h, i18n::tr("appearance.wallpaper_slideshow"), slideshow_enabled_, pal, u, true);
        wy += row_h;

        draw_row_label(wy, row_h, i18n::tr("appearance.change_every"));
        {
            static const int kIntervals[] = {5, 10, 15, 30, 60};
            float tray_w = 240.0f * u, tray_h = 30.0f * u;
            float tray_x = rtl ? (cx + 16.0f * u) : (cx + avail_w - tray_w - 16.0f * u);
            float tray_y = wy + (row_h - tray_h) * 0.5f;
            std::vector<std::string> ilabels;
            int sel_i = -1;
            for (int i = 0; i < 5; ++i) {
                ilabels.push_back(std::to_string(kIntervals[i]) + "m");
                if (slideshow_interval_min_ == kIntervals[i]) sel_i = i;
            }
            auto irects = vaxp::draw_segmented_control(
                canvas, *nisaba::Rect::from_xywh(tray_x, tray_y, tray_w, tray_h),
                ilabels, sel_i, mouse_x_, mouse_y_, pal, u, "seg:obsidian:slideshow_int");
            for (int i = 0; i < 5 && i < static_cast<int>(irects.size()); ++i) {
                rects_slideshow_intervals_.push_back({irects[i], kIntervals[i]});
            }
        }
        wy += row_h;
        vaxp::draw_row_divider(canvas, cx, avail_w, wy, pal, u);

        // Wallpaper Switch Animation (10 sovereign transitions + Random & None)
        {
            const std::string wt_lbl = i18n::tr("appearance.wallpaper_transition");
            float wtx = rtl
                ? (cx + avail_w - 16.0f * u - i18n::utf8_text_width(wt_lbl, 13.0f * u))
                : (cx + 16.0f * u);
            canvas.draw_text(wtx, wy + 22.0f * u, wt_lbl, title_p, 13.0f * u, "sans");
        }
        {
            const float pad_x = 16.0f * u;
            const float gx0 = cx + pad_x;
            const float gy0 = wy + 34.0f * u;
            const float bw = (avail_w - pad_x * 2.0f - tr_gap * static_cast<float>(tr_cols - 1)) / static_cast<float>(tr_cols);
            for (int i = 0; i < 12; ++i) {
                const int c = i % tr_cols;
                const int r = i / tr_cols;
                const float bx = rtl
                    ? (cx + avail_w - pad_x - bw - static_cast<float>(c) * (bw + tr_gap))
                    : (gx0 + static_cast<float>(c) * (bw + tr_gap));
                const float by = gy0 + static_cast<float>(r) * (tr_btn_h + tr_gap);
                auto br = *nisaba::Rect::from_xywh(bx, by, bw, tr_btn_h);
                rects_wp_transitions_.emplace_back(br, kWpTransitions[i].id);

                const bool sel = (wallpaper_transition_ == kWpTransitions[i].id);
                const bool hov = rect_contains(br, mouse_x_, mouse_y_);
                vaxp::draw_button(canvas, br, i18n::tr(kWpTransitions[i].key), hov, sel, pal, u);
            }
        }
        cy += card_h + 24.0f * u;
    }

    const float total_h = (cy + scroll_y_) - start_y + 16.0f * u;
    max_scroll_ = std::max(0.0f, total_h - content_rect.height());
    scroll_y_ = std::clamp(scroll_y_, 0.0f, max_scroll_);
    vaxp::draw_scrollbar(canvas, content_rect, scroll_y_, max_scroll_, total_h, pal, u);
}

void ObsidianView::commit_slider(int idx, float val) {
    auto& cfg = services::ConfigService::instance();
    switch (idx) {
        case 0: cfg.set_island_panel_opacity(val); break;
        case 1: cfg.set_island_capsule_opacity(val); break;
        case 2: cfg.set_island_window_opacity(val); break;
        case 3: cfg.set_island_dock_opacity(val); break;
        case 4: cfg.set_apps_opacity(val); break;
        case 5: cfg.set_launcher_blur_strength(val); break;
        case 6: cfg.set_dock_scale(0.70f + std::clamp(val, 0.0f, 1.0f) * 0.70f); break;
        case 7: cfg.set_dock_icon_scale(0.60f + std::clamp(val, 0.0f, 1.0f) * 0.75f); break;
        case 8: cfg.set_dock_hover_scale(std::clamp(val, 0.0f, 1.0f) * 2.00f); break;
        default: break;
    }
}

void ObsidianView::apply_slider_drag(int idx, float x, bool force_commit) {
    if (idx < 0 || idx >= 9 || rects_sliders_[idx].width() <= 1.0f) return;
    float progress = std::clamp((x - rects_sliders_[idx].left()) / rects_sliders_[idx].width(), 0.0f, 1.0f);
    sliders_[idx] = progress;

    if (idx == 4 && on_window_opacity_preview_) {
        on_window_opacity_preview_(progress);
    }

    auto now = std::chrono::steady_clock::now();
    if (force_commit || (now - last_commit_time_) >= std::chrono::milliseconds(80)) {
        last_commit_time_ = now;
        commit_slider(idx, progress);
    }
}

bool ObsidianView::handle_pointer_down(float x, float y) {
    if (last_content_rect_.width() > 0.0f && !rect_contains(last_content_rect_, x, y)) {
        return false;
    }

    auto& cfg = services::ConfigService::instance();

    for (const auto& [r, mode] : rects_bar_style_) {
        if (rect_contains(r, x, y)) {
            bar_style_ = mode;
            cfg.set_bar_style(mode);
            return true;
        }
    }

    for (const auto& [r, th] : rects_theme_) {
        if (rect_contains(r, x, y)) {
            theme_mode_ = th;
            if (on_theme_changed_) {
                on_theme_changed_(th);
            } else {
                cfg.set_theme(th);
            }
            return true;
        }
    }

    for (const auto& [r, cat] : rects_launcher_cats_) {
        if (rect_contains(r, x, y)) {
            launcher_category_ = cat;
            return true;
        }
    }

    for (const auto& [r, style_id] : rects_launcher_styles_) {
        if (rect_contains(r, x, y)) {
            launcher_style_ = style_id;
            cfg.set_launcher_style(style_id);
            return true;
        }
    }

    for (const auto& [r, style_id] : rects_lock_styles_) {
        if (rect_contains(r, x, y)) {
            lock_style_ = style_id;
            cfg.set_lock_style(style_id);
            return true;
        }
    }

    for (const auto& [r, style_id] : rects_wallpaper_styles_) {
        if (rect_contains(r, x, y)) {
            wallpaper_style_ = style_id;
            cfg.set_wallpaper_style(style_id);
            return true;
        }
    }

    if (rect_contains(rect_reset_opacity_, x, y)) {
        sliders_[0] = 0.30f;
        sliders_[1] = 0.30f;
        sliders_[2] = 0.65f;
        sliders_[3] = 0.30f;
        sliders_[4] = 0.85f;
        sliders_[5] = 0.50f;
        for (int i = 0; i < 6; ++i) commit_slider(i, sliders_[i]);
        if (on_window_opacity_preview_) on_window_opacity_preview_(sliders_[4]);
        return true;
    }

    for (int i = 0; i < 9; ++i) {
        if (rect_contains(rects_sliders_[i], x, y)) {
            dragging_slider_ = i;
            apply_slider_drag(i, x, true);
            return true;
        }
    }

    if (rect_contains(rect_dock_enabled_, x, y)) {
        dock_enabled_ = !dock_enabled_;
        cfg.set_dock_enabled(dock_enabled_);
        return true;
    }

    if (rect_contains(rect_dock_autohide_, x, y)) {
        dock_auto_hide_ = !dock_auto_hide_;
        cfg.set_dock_auto_hide(dock_auto_hide_);
        return true;
    }

    if (rect_contains(rect_dock_intellihide_, x, y)) {
        dock_intelli_hide_ = !dock_intelli_hide_;
        cfg.set_dock_intelli_hide(dock_intelli_hide_);
        return true;
    }

    for (const auto& [r, pos] : rects_dock_positions_) {
        if (rect_contains(r, x, y)) {
            dock_position_ = pos;
            cfg.set_dock_position(pos);
            return true;
        }
    }

    if (rect_contains(rect_clock_widget_, x, y)) {
        show_fraction_clock_ = !show_fraction_clock_;
        cfg.set_show_fraction_clock(show_fraction_clock_);
        return true;
    }

    if (rect_contains(rect_sysmon_widget_, x, y)) {
        show_sysmon_ = !show_sysmon_;
        cfg.set_show_sysmon(show_sysmon_);
        return true;
    }

    if (rect_contains(rect_visualizer_, x, y)) {
        audio_visualizer_ = !audio_visualizer_;
        cfg.set_audio_visualizer(audio_visualizer_);
        return true;
    }

    if (rect_contains(rect_slideshow_toggle_, x, y)) {
        slideshow_enabled_ = !slideshow_enabled_;
        cfg.set_wallpaper_slideshow(slideshow_enabled_);
        return true;
    }

    for (const auto& [r, mins] : rects_slideshow_intervals_) {
        if (rect_contains(r, x, y)) {
            slideshow_interval_min_ = mins;
            cfg.set_wallpaper_slideshow_interval(mins);
            return true;
        }
    }

    for (const auto& [r, tr_id] : rects_wp_transitions_) {
        if (rect_contains(r, x, y)) {
            wallpaper_transition_ = tr_id;
            cfg.set_wallpaper_transition(tr_id);
            return true;
        }
    }

    for (const auto& [r, cnt] : rects_notif_max_) {
        if (rect_contains(r, x, y)) {
            max_visible_notifications_ = cnt;
            cfg.set_notifications_max_visible(cnt);
            return true;
        }
    }

    return false;
}

void ObsidianView::handle_pointer_move(float x, float y) {
    mouse_x_ = x;
    mouse_y_ = y;
    if (dragging_slider_ >= 0) {
        apply_slider_drag(dragging_slider_, x, false);
    }
}

void ObsidianView::handle_pointer_up(float x, float /*y*/) {
    if (dragging_slider_ >= 0) {
        apply_slider_drag(dragging_slider_, x, true);
        dragging_slider_ = -1;
    }
}

bool ObsidianView::handle_scroll(float x, float y, float dy) {
    if (last_content_rect_.width() > 0.0f && !rect_contains(last_content_rect_, x, y)) {
        return false;
    }
    if (max_scroll_ <= 0.0f) return false;
    float step = (std::abs(dy) > 10.0f) ? (dy * 2.5f) : (dy * 36.0f);
    scroll_y_ = std::clamp(scroll_y_ - step, 0.0f, max_scroll_);
    return true;
}

} // namespace settings
