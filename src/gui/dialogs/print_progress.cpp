/**
 * @file print_progress.cpp
 * @author Radek Vana
 * @date 2021-03-04
 */

#include "print_progress.hpp"
#include <guiconfig/GuiDefaults.hpp>
#include "WindowMenuSpin.hpp"
#include "fonts.hpp"
#include <config_store/store_instance.hpp>
#include <img_resources.hpp>
#include <guiconfig/guiconfig.h>
#include <MItem_tools.hpp>
#include <common/gcode/gcode_info_scan.hpp>
#include <common/marlin_vars.hpp>
#include <logging/log.hpp>

LOG_COMPONENT_REF(GUI);

namespace {
constexpr const char *finish_print_text = N_("Print finished");
constexpr const char *stop_print_text = N_("Print stopped");
constexpr size_t text_baseline_y { GuiDefaults::ProgressThumbnailRect.Height() + GuiDefaults::ProgressBarHeight + GuiDefaults::ProgressTextTopOffset };
constexpr auto more_icon_res { &img::arrow_right_10x16 };
constexpr size_t icon_size_x { more_icon_res->w };
constexpr size_t icon_size_y { more_icon_res->h };
constexpr size_t text_left_side_offset { 12 };
constexpr size_t icon_right_side_offset { 12 };
constexpr size_t icon_x_offset { icon_size_x + icon_right_side_offset };

/**
 * @brief Print progress has three columns:
 * LEFT TEXT .... MIDDLE TEXT ... PROGRESS % + 'more' icon
 * MIDDLE TEXT is not available on narrow screens
 */

constexpr size_t text_label_height { 16 };
constexpr size_t text_value_height { 22 };
constexpr size_t text_value_y_offset { 4 }; // additional offset of value row from label

constexpr size_t inter_col_offsets { 10 };

#if HAS_LARGE_DISPLAY()
constexpr size_t left_column_width { (GuiDefaults::ProgressThumbnailRect.Width() - text_left_side_offset - icon_right_side_offset - inter_col_offsets * 2) / 3 };
// The middle column directly follows the left one, the offset between them is its padding.
// That way the two columns repaint the whole area of the wide estime_value.
constexpr size_t middle_column_start_x { text_left_side_offset + left_column_width };
constexpr size_t middle_column_width { inter_col_offsets + left_column_width + inter_col_offsets };

// The end time as a timestamp needs also the middle column. It is available when no change is ahead.
constexpr size_t estime_value_wide_width { left_column_width * 2 };

constexpr size_t info_text_width { left_column_width * 2 + inter_col_offsets };

#elif HAS_MINI_DISPLAY()
constexpr size_t left_column_width { (GuiDefaults::ProgressThumbnailRect.Width() - text_left_side_offset - icon_right_side_offset - inter_col_offsets) / 2 };

constexpr size_t info_text_width { left_column_width };
#endif

constexpr size_t progress_num_icon_offset { 10 };
constexpr size_t progress_num_width { left_column_width - icon_size_x - progress_num_icon_offset };
constexpr size_t progress_num_x_offset { icon_x_offset + progress_num_width + progress_num_icon_offset };
constexpr size_t progress_num_height { GuiDefaults::ProgressTextHeight - GuiDefaults::ProgressTextTopOffset };

#if HAS_LARGE_DISPLAY()
constexpr auto progress_num_font { Font::large };
constexpr int right_side_perc_magic_number { 4 }; // magic number to align text from left_value with percent-text from progress_num font
constexpr int right_side_icon_magic_number { -right_side_perc_magic_number }; // align icon with percentile

#elif HAS_MINI_DISPLAY()
constexpr auto progress_num_font { Font::big };
constexpr int right_side_perc_magic_number { 0 };
constexpr int right_side_icon_magic_number { -5 };
#endif

constexpr auto progress_num_y_baseline { GuiDefaults::ProgressThumbnailRect.Height() + GuiDefaults::ProgressBarHeight + right_side_perc_magic_number };

constexpr auto icon_y_baseline {
    static_cast<Rect16::Y_t>((GuiDefaults::ScreenHeight - progress_num_y_baseline) / 2 - icon_size_y / 2 + progress_num_y_baseline + right_side_icon_magic_number)
};

static_assert(width(progress_num_font) * 4 <= progress_num_width);
static_assert(height(progress_num_font) <= progress_num_height);
#if HAS_LARGE_DISPLAY()
static_assert(middle_column_start_x + middle_column_width <= GuiDefaults::ScreenWidth - progress_num_x_offset);
static_assert(text_left_side_offset + estime_value_wide_width <= middle_column_start_x + middle_column_width);
#endif

} // namespace

PrintProgress::PrintProgress(window_t *parent)
    : DialogTimed(config_store().print_progress_time.get() != MI_PRINT_PROGRESS_TIME::config.special_value ? parent : nullptr, GuiDefaults::RectScreen, 1000 * getTime())
    , estime_label(this, Rect16(text_left_side_offset, text_baseline_y, left_column_width, text_label_height), is_multiline::no)
    , estime_value(this, Rect16(text_left_side_offset, text_baseline_y + text_label_height + text_value_y_offset,
#if HAS_LARGE_DISPLAY()
                             estime_value_wide_width,
#else
                             left_column_width,
#endif
                             text_value_height),
          is_multiline::no)
#if HAS_LARGE_DISPLAY()
    , change_label(this, Rect16(middle_column_start_x, text_baseline_y, middle_column_width, text_label_height), is_multiline::no)
    , change_value(this, Rect16(middle_column_start_x, text_baseline_y + text_label_height + text_value_y_offset, middle_column_width, text_value_height), is_multiline::no)
#endif
    , info_text(this, Rect16(text_left_side_offset, text_baseline_y + text_label_height, info_text_width, text_value_height), is_multiline::no)
    , progress_bar(this, Rect16(Left(), GuiDefaults::ProgressThumbnailRect.Height(), Width(), GuiDefaults::ProgressBarHeight))
    , progress_num(this, Rect16(Width() - progress_num_x_offset, progress_num_y_baseline, progress_num_width, progress_num_height))
    , thumbnail(this, GuiDefaults::ProgressThumbnailRect, GuiDefaults::OldSlicerProgressImgWidth)
    , more_icon(this, Rect16(Width() - icon_x_offset, icon_y_baseline, icon_size_x, icon_size_y), more_icon_res)
    , gcode_info(GCodeInfo::getInstance())
    , time_end_format(PT_t::init)
    , mode(ProgressMode_t::PRINTING_INIT) {

    info_text.set_font(Font::big);
    info_text.SetPadding({ 0, 0, 0, 0 });
    info_text.SetAlignment(Align_t::LeftCenter());
    info_text.SetText(_(finish_print_text));
    info_text.Hide();

    estime_label.set_font(Font::small);
    estime_label.SetPadding({ 0, 0, 0, 0 });
    estime_label.SetAlignment(Align_t::LeftTop());
    estime_label.SetTextColor(COLOR_SILVER);

#if HAS_LARGE_DISPLAY()
    change_label.set_font(Font::small);
    change_label.SetPadding({ inter_col_offsets, 0, 0, 0 });
    change_label.SetAlignment(Align_t::LeftTop());
    change_label.SetTextColor(COLOR_SILVER);
    change_label.set_check_overflow(false); // some of the translations are too long
    change_label.SetText(_("Next change in"));
    change_label.Hide();

    change_value.set_font(Font::big);
    change_value.SetPadding({ inter_col_offsets, 0, 0, 0 });
    change_value.SetAlignment(Align_t::LeftTop());
    change_value.Hide();
#endif

    updateEsTime();

    estime_value.set_font(Font::big);
    estime_value.SetPadding({ 0, 0, 0, 0 });
    estime_value.SetAlignment(Align_t::LeftTop());

    progress_num.SetAlignment(Align_t::Center());
    progress_num.set_font(progress_num_font);
}

void PrintProgress::init_gcode_info() {
    if (!gcode_info.is_loaded()) {
        gcode_info_scan::start_scan();
    }
}

uint16_t PrintProgress::getTime() {
    int val = config_store().print_progress_time.get();
    val = std::clamp<int>(val, MI_PRINT_PROGRESS_TIME::config.min_value, MI_PRINT_PROGRESS_TIME::config.max_value);
    return val;
}

void PrintProgress::show_col_text_fields() {
    estime_label.Show();
    estime_value.Show();
}

void PrintProgress::hide_col_text_fields() {
    estime_label.Hide();
    estime_value.Hide();
#if HAS_LARGE_DISPLAY()
    set_change_column_shown(false);
#endif
}

#if HAS_LARGE_DISPLAY()
void PrintProgress::set_change_column_shown(bool set) {
    if (change_column_shown == set) {
        return;
    }
    change_column_shown = set;

    change_label.set_visible(set);
    change_value.set_visible(set);

    Rect16 rect = estime_value.GetRect();
    rect = Rect16::Width_t { static_cast<uint16_t>(set ? left_column_width : estime_value_wide_width) };
    estime_value.SetRect(rect);
    estime_value.Invalidate();

    // Switch between the timestamp and the countdown right away, not with the next change of the time
    time_end_format = PT_t::init;
}

void PrintProgress::update_change_column() {
    // Set by M73 C/D, the slicer emits it for M600 and M601
    const uint32_t time_to_change = marlin_vars().time_to_pause;
    const bool change_ahead = (time_to_change != marlin_server::TIME_TO_END_INVALID);
    set_change_column_shown(change_ahead);
    if (!change_ahead) {
        return;
    }

    std::array<char, std::tuple_size_v<decltype(change_value_buffer)>> new_value;
    PrintTime::print_formatted_duration(time_to_change, new_value);
    if (marlin_vars().print_speed != 100) {
        strlcat(new_value.data(), "?", new_value.size()); // same marker as on the printing screen
    }

    if (strcmp(new_value.data(), change_value_buffer.data()) != 0) {
        change_value_buffer = new_value;
        change_value.SetText(string_view_utf8::MakeRAM(change_value_buffer.data()));
        change_value.Invalidate(); // SetText does not notice a changed content of the same buffer
    }
}
#endif

void PrintProgress::UpdateTexts() {
    switch (mode) {
    case ProgressMode_t::PRINTING_INIT:
        show_col_text_fields();
        info_text.Hide();
        mode = ProgressMode_t::PRINTING;
        [[fallthrough]];
    case ProgressMode_t::PRINTING:
        updateEsTime();
        break;
    case ProgressMode_t::STOPPED_INIT:
        hide_col_text_fields();
        info_text.SetText(_(stop_print_text));
        info_text.Show();
        mode = ProgressMode_t::END_PREVIEW;
        break;
    case ProgressMode_t::FINISHED_INIT:
        hide_col_text_fields();
        info_text.SetText(_(finish_print_text));
        info_text.Show();
        thumbnail.Invalidate();
        mode = ProgressMode_t::END_PREVIEW;
        break;
    default:
        break;
    }
}

void PrintProgress::updateLoop(visibility_changed_t visibility_changed) {

    // ProgressMode_t::STOPPED_INIT invokes Invalidate(), due to black screen bug during Stopping from plink/Connect
    if (visibility_changed == visibility_changed_t::yes || mode == ProgressMode_t::STOPPED_INIT) {
        thumbnail.Invalidate();
    }

    UpdateTexts();
}

void PrintProgress::updateEsTime() {
#if HAS_LARGE_DISPLAY()
    update_change_column();
    const bool force_countdown = change_column_shown;
#else
    constexpr bool force_countdown = false;
#endif

    PT_t time_format = print_time.update_loop(time_end_format, &estime_value, nullptr, force_countdown); // cannot return init

    if (time_format != time_end_format) {
        switch (time_format) {
        case PT_t::init: // should not happen
            return;
        case PT_t::countdown:
            estime_label.SetText(_(PrintTime::EN_STR_COUNTDOWN));
            break;
        case PT_t::timestamp:
            estime_label.SetText(_(PrintTime::EN_STR_TIMESTAMP));
            break;
        }

        time_end_format = time_format;
    }
}

void PrintProgress::Pause() {
    pauseDialog();
    thumbnail.pauseDeinit();
}

void PrintProgress::Resume() {
    // Since the gcode was already read in media prefetch, it should be known whether there is a  progress thumbnail to begin with and therefore can be checked before opening a trying to load it.
    if (gcode_info.has_progress_thumbnail()) {
        thumbnail.pauseReinit();
        resumeDialog();
    } else {
        disableDialog();
    }
}

void PrintProgress::FinishedMode() {
    if (mode != ProgressMode_t::END_PREVIEW) { // For avoiding redundant operations
        mode = ProgressMode_t::FINISHED_INIT;
    }
}

void PrintProgress::StoppedMode() {
    if (mode != ProgressMode_t::END_PREVIEW) { // For avoiding redundant operations
        mode = ProgressMode_t::STOPPED_INIT;
    }
}

void PrintProgress::PrintingMode() {
    if (mode != ProgressMode_t::PRINTING) { // For avoiding redundant operations
        mode = ProgressMode_t::PRINTING_INIT;
    }
}
