#pragma once

#include "esphome.h"
#include "display_helpers.h"

// The shared header bar and the temperature
// formatting live in weather_helpers.h (acyclic: it
// pulls only display_helpers and battery_helpers)
#include "weather_helpers.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>


// ==================================================
// Heating page configuration
// ==================================================

// Up to four climate.* entities, one row per room;
// built in the display lambda from the climate_N
// substitutions (substitutions do not expand inside
// include headers — the same bridge as
// demo_missing_list)
constexpr int HEATING_SLOT_COUNT = 4;

constexpr const char *HEATING_PAGE_TITLE = "Heizung";

struct HeatingSlotConfig {
  std::array<std::string, HEATING_SLOT_COUNT> entity_ids;
  std::array<std::string, HEATING_SLOT_COUNT> names;
  std::array<bool, HEATING_SLOT_COUNT> enabled;
};

// One visible row of the heating page, collected
// before drawing so the row count decides the even
// distribution inside the content box
struct HeatingRow {
  std::string name;
  float current;
  // NAN while the thermostat serves no target (some
  // drop it while off/idle) — the row shows --°
  float target;
  // nullptr = no state icon (an idle room keeps a
  // clean row)
  const char *icon;
};


// ==================================================
// Demo thermostats
// ==================================================

struct DemoThermostat {
  std::string name;
  float current;
  float target;
  std::string mode;
  std::string action;
};

// Canned thermostats for demo mode, filled by
// load_demo_data in demo_helpers.h. Lives here as a
// plain C++ global because ESPHome generates globals:
// storage before including this file, so a custom
// type cannot be used in a globals: entry (the same
// bridge as forecast_slots)
inline std::vector<DemoThermostat> demo_thermostats;


// ==================================================
// Room name
// ==================================================

// The configured name wins; an empty one derives
// from the entity id: climate.wohnzimmer →
// "Wohnzimmer" (prefix stripped, underscores become
// spaces, first letter capitalized — entity ids are
// ASCII lowercase by HA spec)
inline std::string heating_display_name(
    const std::string &entity_id,
    const std::string &configured_name
) {
  if (!configured_name.empty()) {
    return configured_name;
  }

  std::string name = entity_id;

  const size_t dot = name.find('.');

  if (dot != std::string::npos) {
    name = name.substr(dot + 1);
  }

  for (char &c : name) {
    if (c == '_') {
      c = ' ';
    }
  }

  if (!name.empty() && name[0] >= 'a' && name[0] <= 'z') {
    name[0] = name[0] - 'a' + 'A';
  }

  return name;
}


// ==================================================
// Slot accessors
// ==================================================

// Per-slot reads of the push-based climate
// subscriptions. Only the proven id(x).state /
// id(x).has_state() patterns — no &id(...) pointer
// storage, whose generated type the compiler cannot
// pin down for a generic slot index. Each accessor
// is a 4-case switch over the slot index (slots
// 0..3 map to the climate_1..4_* YAML entities)

// A current temperature has arrived for this slot
inline bool heating_slot_has_current(int slot) {
  switch (slot) {
    case 0:
      return id(climate_1_current).has_state() &&
             !isnan(id(climate_1_current).state);
    case 1:
      return id(climate_2_current).has_state() &&
             !isnan(id(climate_2_current).state);
    case 2:
      return id(climate_3_current).has_state() &&
             !isnan(id(climate_3_current).state);
    case 3:
      return id(climate_4_current).has_state() &&
             !isnan(id(climate_4_current).state);
  }

  return false;
}

// Room temperature (NAN while unset)
inline float heating_slot_current(int slot) {
  switch (slot) {
    case 0: return id(climate_1_current).state;
    case 1: return id(climate_2_current).state;
    case 2: return id(climate_3_current).state;
    case 3: return id(climate_4_current).state;
  }

  return NAN;
}

// Target temperature (NAN while unset — some
// thermostats drop the attribute while off/idle)
inline float heating_slot_target(int slot) {
  switch (slot) {
    case 0: return id(climate_1_target).state;
    case 1: return id(climate_2_target).state;
    case 2: return id(climate_3_target).state;
    case 3: return id(climate_4_target).state;
  }

  return NAN;
}

// HA's "unavailable" / "unknown" sentinels and the
// pre-first-state empty string normalize to "" —
// callers treat "" as "no data"
inline std::string heating_normalized_state(
    const std::string &state
) {
  if (
      state.empty() ||
      state == "unavailable" ||
      state == "unknown"
  ) {
    return "";
  }

  return state;
}

// hvac mode (the climate entity's state: heat, off,
// auto, ...)
inline std::string heating_slot_mode(int slot) {
  switch (slot) {
    case 0:
      return heating_normalized_state(
          id(climate_1_mode).state);
    case 1:
      return heating_normalized_state(
          id(climate_2_mode).state);
    case 2:
      return heating_normalized_state(
          id(climate_3_mode).state);
    case 3:
      return heating_normalized_state(
          id(climate_4_mode).state);
  }

  return "";
}

// hvac_action attribute (heating, idle, off, ...);
// absent on some integrations
inline std::string heating_slot_action(int slot) {
  switch (slot) {
    case 0:
      return heating_normalized_state(
          id(climate_1_action).state);
    case 1:
      return heating_normalized_state(
          id(climate_2_action).state);
    case 2:
      return heating_normalized_state(
          id(climate_3_action).state);
    case 3:
      return heating_normalized_state(
          id(climate_4_action).state);
  }

  return "";
}


// ==================================================
// State icon
// ==================================================

// The row's state icon: the hvac_action attribute
// when the integration serves it (heating → flame,
// cooling → snowflake, off → power), else derived
// from the hvac mode. nullptr = draw nothing — an
// idle room keeps a clean row
inline const char *heating_state_icon(
    const std::string &action,
    const std::string &mode
) {
  if (action == "heating") {
    return "\U0000EC2C";  // flame
  }

  if (action == "cooling") {
    return "\U0000EC0B";  // snowflake
  }

  if (action == "off") {
    return "\U0000EB0D";  // power
  }

  // No usable action: fall back to the mode
  if (mode == "off") {
    return "\U0000EB0D";  // power
  }

  return nullptr;
}


// ==================================================
// Heating page
// ==================================================

inline void draw_heating_page(
    display::Display &it,
    const HeatingSlotConfig &config
) {
  const int W = it.get_width();
  const int H = it.get_height();

  constexpr int MARGIN = 5;
  constexpr int GAP = 10;
  constexpr int CORNER_RADIUS = 2;

  const int HEADER_HEIGHT = H * 12 / 100;

  // Horizontal padding of the row content inside
  // the box, the same inset the header uses for
  // its groups
  constexpr int BOX_INSET = 15;

  // The room name column: ~30% of the box width,
  // fitted with an ellipsis when longer
  constexpr int NAME_WIDTH_PERCENT = 30;

  // Fixed column mark for the current temperatures
  // (fraction of the box width), so they align into
  // a column across rows instead of floating with
  // the name widths
  constexpr int CURRENT_X_PERCENT = 40;

  // Gap between the target column and the reserved
  // state-icon column
  constexpr int TARGET_ICON_GAP = 10;

  // Shared header bar with the page title
  draw_header_bar(it, HEATING_PAGE_TITLE);

  // One full-width content box below the header,
  // same geometry as the dashboard's panels
  const int content_y = MARGIN + HEADER_HEIGHT + GAP;
  const int content_height = H - content_y - MARGIN;
  const int content_width = W - 2 * MARGIN;

  rounded_rectangle(
      it,
      MARGIN,
      content_y,
      content_width,
      content_height,
      CORNER_RADIUS
  );

  // Collect the visible rows first: their count
  // decides the even distribution inside the box.
  // Demo mode ignores the enabled flags — canned
  // data is the point, the demo rooms show
  // regardless of the production slot configuration
  std::vector<HeatingRow> rows;

  if (id(demo_mode_enabled)) {
    for (const DemoThermostat &demo : demo_thermostats) {
      HeatingRow row;

      row.name = demo.name;
      row.current = demo.current;
      row.target = demo.target;
      row.icon =
          heating_state_icon(demo.action, demo.mode);

      rows.push_back(row);
    }
  } else {
    for (int slot = 0; slot < HEATING_SLOT_COUNT; slot++) {
      // A row is visible when its slot is enabled
      // AND a current temperature has arrived; a
      // slot whose entity does not exist never
      // receives a state and stays hidden
      if (
          !config.enabled[slot] ||
          !heating_slot_has_current(slot)
      ) {
        continue;
      }

      HeatingRow row;

      row.name = heating_display_name(
          config.entity_ids[slot],
          config.names[slot]);
      row.current = heating_slot_current(slot);
      row.target = heating_slot_target(slot);
      row.icon = heating_state_icon(
          heating_slot_action(slot),
          heating_slot_mode(slot));

      rows.push_back(row);
    }
  }

  ESP_LOGI(
      "heating",
      "Heating page: %d rooms",
      static_cast<int>(rows.size())
  );

  if (rows.empty()) {
    // No visible slot: centered placeholder inside
    // the box instead of an empty frame
    const std::string text = "Keine Thermostat-Daten";

    const Size size =
        measure_text(it, text.c_str(), &id(Inter_medium));

    it.print(
        MARGIN + (content_width - size.width) / 2,
        content_y + (content_height - size.height) / 2,
        &id(Inter_medium),
        display::TextAlign::TOP_LEFT,
        text.c_str()
    );

    return;
  }

  // Rows distributed evenly over the box height;
  // every element of a row is centered on the row's
  // vertical midline (same-height elements share a
  // y, icons center against the text like the UV
  // icon in draw_current_weather)
  const int row_h =
      content_height / static_cast<int>(rows.size());

  // The state icon column: widest of the possible
  // glyphs, so the target column stays put across
  // rows regardless of which icon (if any) a row
  // shows
  const Size icon_column_size =
      get_largest_icon_size(
          it,
          &id(font_tabler_small),
          {
              "\U0000EC2C",  // flame
              "\U0000EC0B",  // snowflake
              "\U0000EB0D"   // power
          }
      );

  const int icon_right_x =
      MARGIN + content_width - BOX_INSET;

  const int target_right_x =
      icon_right_x - icon_column_size.width -
      TARGET_ICON_GAP;

  const Size arrow_size =
      measure_text(
          it,
          "\U0000EA1F",  // arrow-right
          &id(font_tabler_small)
      );

  for (size_t i = 0; i < rows.size(); i++) {
    const HeatingRow &row = rows[i];

    const int row_y =
        content_y + static_cast<int>(i) * row_h;

    const int mid_y = row_y + row_h / 2;

    // Room name, left, fitted into the name column
    const std::string name =
        fit_text(
            it,
            row.name,
            &id(Inter_medium),
            content_width * NAME_WIDTH_PERCENT / 100
        );

    const Size name_size =
        measure_text(it, name.c_str(), &id(Inter_medium));

    it.print(
        MARGIN + BOX_INSET,
        mid_y - name_size.height / 2,
        &id(Inter_medium),
        display::TextAlign::TOP_LEFT,
        name.c_str()
    );

    // Current temperature, one decimal. The ±0.5°
    // zero bucket in display_temperature targets
    // the integer rendering elsewhere; a one-
    // decimal row accepts its rare -0.0 artifact
    char current_text[12];

    snprintf(
        current_text,
        sizeof(current_text),
        "%.1f°",
        display_temperature(row.current)
    );

    const Size current_size =
        measure_text(
            it,
            current_text,
            &id(Inter_medium)
        );

    it.print(
        MARGIN + content_width * CURRENT_X_PERCENT / 100,
        mid_y - current_size.height / 2,
        &id(Inter_medium),
        display::TextAlign::TOP_LEFT,
        current_text
    );

    // Target temperature, right-aligned in its
    // column so targets line up across rows;
    // "--°" while the thermostat serves no target
    char target_text[12];

    if (isnan(row.target)) {
      snprintf(
          target_text,
          sizeof(target_text),
          "--°"
      );
    } else {
      snprintf(
          target_text,
          sizeof(target_text),
          "%.1f°",
          display_temperature(row.target)
      );
    }

    const Size target_size =
        measure_text(
            it,
            target_text,
            &id(Inter_medium)
        );

    const int target_x =
        target_right_x - target_size.width;

    it.print(
        target_x,
        mid_y - target_size.height / 2,
        &id(Inter_medium),
        display::TextAlign::TOP_LEFT,
        target_text
    );

    // Arrow between current and target, hugging
    // the target text with the usual icon↔text
    // pair gap (the global icon_value_gap setting)
    it.print(
        target_x - id(icon_value_gap) - arrow_size.width,
        mid_y - arrow_size.height / 2,
        &id(font_tabler_small),
        display::TextAlign::TOP_LEFT,
        "\U0000EA1F"  // arrow-right
    );

    // State icon, right-aligned; nullptr draws
    // nothing (an idle room keeps a clean row)
    if (row.icon != nullptr) {
      const Size icon_size =
          measure_text(
              it,
              row.icon,
              &id(font_tabler_small)
          );

      it.print(
          icon_right_x - icon_size.width,
          mid_y - icon_size.height / 2,
          &id(font_tabler_small),
          display::TextAlign::TOP_LEFT,
          row.icon
      );
    }
  }
}
