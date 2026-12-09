#pragma once

#include "esphome.h"

#include <algorithm>


// ==================================================
// Date names
// ==================================================

// ISO weekday, 1 = Monday .. 7 = Sunday
inline const char *weekday_name(int weekday) {
  static const char *names[7] = {
      "Montag",
      "Dienstag",
      "Mittwoch",
      "Dönerstag",
      "Freitag",
      "Samstag",
      "Sonntag"
  };

  return names[weekday - 1];
}

inline const char *month_name(int month) {
  static const char *names[12] = {
      "Januar", "Februar", "März", "April",
      "Mai", "Juni", "Juli", "August",
      "September", "Oktober", "November", "Dezember"
  };

  return names[month - 1];
}


// ==================================================
// Size
// ==================================================

struct Size {
  int width;
  int height;
};


// ==================================================
// Measure text
// ==================================================

inline Size measure_text(
    display::Display &it,
    const char *text,
    display::BaseFont *font
) {
  int x1;
  int y1;
  int width;
  int height;

  it.get_text_bounds(
      0,
      0,
      text,
      font,
      display::TextAlign::TOP_LEFT,
      &x1,
      &y1,
      &width,
      &height
  );

  return {width, height};
}


// ==================================================
// Largest icon size
// ==================================================

inline Size get_largest_icon_size(
    display::Display &it,
    display::BaseFont *font,
    const std::vector<const char *> &icons
) {
  Size largest = {0, 0};

  for (const char *icon : icons) {
    const Size size =
        measure_text(it, icon, font);

    if (size.width > largest.width) {
      largest.width = size.width;
    }

    if (size.height > largest.height) {
      largest.height = size.height;
    }
  }

  return largest;
}


// ==================================================
// Dithered (grey) rectangle for 1-bit displays
// ==================================================

inline void grey_rectangle(
    display::Display &it,
    int x,
    int y,
    int width,
    int height,
    int radius = 0,
    int density = 2
) {
  int w = width;
  int h = height;

  if (radius > 0) {
    if (radius > w / 2) {
      radius = w / 2;
    }

    if (radius > h / 2) {
      radius = h / 2;
    }

    // The dot lattice samples the corner circle
    // boundary. With odd dimensions the right/bottom
    // corner centers share the lattice phase of the
    // left/top ones, so all four corners render
    // identically instead of being shifted by a pixel
    if ((w & 1) == 0) {
      w--;
    }

    if ((h & 1) == 0) {
      h--;
    }
  }

  const int right = x + w - 1;
  const int bottom = y + h - 1;

  for (int py = y; py <= bottom; py++) {
    // Aligned dot grid: one dot every density pixels
    // in both axes, anchored to the rectangle origin,
    // so the dots don't form diagonals
    if ((py - y) % density != 0) {
      continue;
    }

    for (int px = x; px <= right; px++) {
      if ((px - x) % density != 0) {
        continue;
      }

      // Skip pixels outside the rounded corners: the
      // nearest corner center is the clamped position
      if (radius > 0) {
        const int cx =
            std::clamp(
                px,
                x + radius,
                right - radius
            );

        const int cy =
            std::clamp(
                py,
                y + radius,
                bottom - radius
            );

        const int dx = px - cx;
        const int dy = py - cy;

        if (
            dx * dx + dy * dy > radius * radius
        ) {
          continue;
        }
      }

      it.draw_pixel_at(px, py);
    }
  }
}


// ==================================================
// Rounded rectangle
// ==================================================

inline void rounded_rectangle(
    display::Display &it,
    int x,
    int y,
    int width,
    int height,
    int radius
) {
  if (radius < 1) {
    radius = 1;
  }

  if (radius > width / 2) {
    radius = width / 2;
  }

  if (radius > height / 2) {
    radius = height / 2;
  }

  const int right = x + width;
  const int bottom = y + height;

  // Straight edges
  it.line(
      x + radius,
      y,
      right - radius,
      y
  );

  it.line(
      right,
      y + radius,
      right,
      bottom - radius
  );

  it.line(
      right - radius,
      bottom,
      x + radius,
      bottom
  );

  it.line(
      x,
      bottom - radius,
      x,
      y + radius
  );

  // Top-left
  it.start_clipping(
      x,
      y,
      x + radius + 1,
      y + radius + 1
  );

  it.circle(
      x + radius,
      y + radius,
      radius
  );

  it.end_clipping();

  // Top-right
  it.start_clipping(
      right - radius,
      y,
      right + 1,
      y + radius + 1
  );

  it.circle(
      right - radius,
      y + radius,
      radius
  );

  it.end_clipping();

  // Bottom-right
  it.start_clipping(
      right - radius,
      bottom - radius,
      right + 1,
      bottom + 1
  );

  it.circle(
      right - radius,
      bottom - radius,
      radius
  );

  it.end_clipping();

  // Bottom-left
  it.start_clipping(
      x,
      bottom - radius,
      x + radius + 1,
      bottom + 1
  );

  it.circle(
      x + radius,
      bottom - radius,
      radius
  );

  it.end_clipping();
}


// ==================================================
// Debug box
// ==================================================

inline void draw_icon_box(
    display::Display &it,
    int x,
    int y,
    int width,
    int height,
    bool debug = false
) {
  if (debug) {
    it.rectangle(
        x - width / 2,
        y,
        width,
        height
    );
  }
}


// ==================================================
// Icon + text pair (centered or left-aligned)
// ==================================================

inline void draw_icon_text_pair(
    display::Display &it,
    int x,
    int y,
    const char *icon,
    display::BaseFont *icon_font,
    const char *text,
    display::BaseFont *text_font,
    int gap = 2,
    bool centered = true
) {
  const Size icon_size =
      measure_text(it, icon, icon_font);

  const Size text_size =
      measure_text(it, text, text_font);

  const int total_width =
      icon_size.width + gap + text_size.width;

  const int start_x =
      centered ? x - total_width / 2 : x;

  it.printf(
      start_x,
      y,
      icon_font,
      display::TextAlign::TOP_LEFT,
      "%s",
      icon
  );

  it.print(
      start_x + icon_size.width + gap,
      y,
      text_font,
      display::TextAlign::TOP_LEFT,
      text
  );
}


// ==================================================
// Strip emoji (fonts only carry Latin glyphs, so
// emoji would render as empty boxes)
// ==================================================

// Removes emoji codepoints (and their joiners / variation
// selectors) from a UTF-8 string, then collapses the runs
// of spaces they leave behind and trims both ends
inline std::string strip_emoji(
    const std::string &in
) {
  std::string out;
  out.reserve(in.size());

  size_t i = 0;

  while (i < in.size()) {
    const unsigned char c =
        static_cast<unsigned char>(in[i]);

    size_t len = 1;
    uint32_t cp = c;

    if (c >= 0xF0) {
      len = 4;
      cp = c & 0x07;
    } else if (c >= 0xE0) {
      len = 3;
      cp = c & 0x0F;
    } else if (c >= 0xC0) {
      len = 2;
      cp = c & 0x1F;
    } else if (c >= 0x80) {
      // Stray continuation byte: drop it
      i++;
      continue;
    }

    if (i + len > in.size()) {
      // Truncated sequence at the end: drop it
      break;
    }

    for (size_t k = 1; k < len; k++) {
      cp =
          (cp << 6) |
          (static_cast<unsigned char>(in[i + k]) & 0x3F);
    }

    const bool emoji =
        (cp >= 0x1F000 && cp <= 0x1FAFF) ||  // pictographs, flags
        (cp >= 0x2600 && cp <= 0x27BF) ||    // symbols, dingbats
        (cp >= 0x2B00 && cp <= 0x2BFF) ||    // stars, arrows
        (cp >= 0x2300 && cp <= 0x23FF) ||    // watch, hourglass
        (cp >= 0xFE00 && cp <= 0xFE0F) ||    // variation selectors
        (cp >= 0xE0020 && cp <= 0xE007F) ||  // tag characters
        cp == 0x200D ||                      // zero width joiner
        cp == 0x20E3 ||                      // keycap combiner
        cp == 0x203C ||                      // !!
        cp == 0x2049;                        // !?

    if (!emoji) {
      // Collapse consecutive spaces
      if (
          c == ' ' &&
          (out.empty() || out.back() == ' ')
      ) {
        i += len;
        continue;
      }

      out.append(in, i, len);
    }

    i += len;
  }

  // Trim trailing space
  while (!out.empty() && out.back() == ' ') {
    out.pop_back();
  }

  return out;
}


// ==================================================
// Fit text (truncate with ellipsis if too wide)
// ==================================================

inline std::string fit_text(
    display::Display &it,
    const std::string &text,
    display::BaseFont *font,
    int max_width
) {
  if (
      measure_text(
          it,
          text.c_str(),
          font
      ).width <= max_width
  ) {
    return text;
  }

  std::string fitted = text;

  while (fitted.size() > 1) {
    // Drop the last UTF-8 code point
    size_t drop = 1;

    while (
        drop < fitted.size() &&
        (static_cast<unsigned char>(
             fitted[fitted.size() - drop]
         ) & 0xC0) == 0x80
    ) {
      drop++;
    }

    fitted.resize(fitted.size() - drop);

    if (
        measure_text(
            it,
            (fitted + "…").c_str(),
            font
        ).width <= max_width
    ) {
      return fitted + "…";
    }
  }

  return "…";
}


// ==================================================
// Pages
// ==================================================

// The display never redraws on its own
// (update_interval: never), so a page switch calls
// the update itself. A press landing during an
// in-flight fetch cycle just adds one extra partial
// refresh — the cycle's own redraw then renders
// whatever page is current by then. Page-switch
// updates count toward full_update_every: 20 like
// every other redraw, so ghosting from page flips
// self-cleans. The page global is RAM-only
// (restore_value: false), so every boot / deep-sleep
// wake starts on the dashboard
constexpr int PAGE_DASHBOARD = 0;
constexpr int PAGE_HEATING = 1;
constexpr int PAGE_COUNT = 2;

// Next / previous page, wrap-around; called as the
// first action of the white buttons' on_press, ahead
// of the awake-window extension and the HA event
// trigger (which stay untouched)
inline void page_next() {
  id(current_page) = (id(current_page) + 1) % PAGE_COUNT;

  ESP_LOGI("display", "Page -> %d", id(current_page));

  id(epaper_display).update();
}

inline void page_prev() {
  id(current_page) =
      (id(current_page) + PAGE_COUNT - 1) % PAGE_COUNT;

  ESP_LOGI("display", "Page -> %d", id(current_page));

  id(epaper_display).update();
}

// The heating page: only a big centered ":)" —
// full-screen, no header, no data. Centered with the
// same measure-then-place idiom as the other draw
// helpers (TextAlign::TOP_LEFT plus computed x/y)
inline void draw_heating_page(display::Display &it) {
  const Size size =
      measure_text(it, ":)", &id(Montserrat_large));

  it.print(
      (it.get_width() - size.width) / 2,
      (it.get_height() - size.height) / 2,
      &id(Montserrat_large),
      display::TextAlign::TOP_LEFT,
      ":)"
  );
}
