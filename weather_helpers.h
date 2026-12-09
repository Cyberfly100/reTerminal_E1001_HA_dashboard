#pragma once

#include "display_helpers.h"

// The header bar's battery group lives in
// battery_helpers.h (acyclic: it includes only
// display_helpers)
#include "battery_helpers.h"

#include <algorithm>
#include <cmath>
#include <cstring>


// ==================================================
// Weather condition icons
// ==================================================

inline const std::vector<const char *> &weather_condition_icons() {
  static const std::vector<const char *> icons = {
    "\U0000ECE7", // moon-stars (clear-night)
    "\U0000EA76", // cloud (cloudy)
    "\U0000ECD9", // cloud-fog (fog)
    "\U0000EE92", // grain (hail)
    "\U0000F84B", // cloud-bolt (lightning)
    "\U0000EA74", // cloud-storm (lightning-rainy)
    "\U0000EFAA", // haze (partlycloudy)
    "\U0000FC12", // droplets (pouring)
    "\U0000EA72", // cloud-rain (rainy)
    "\U0000EC0B", // snowflake (snowy)
    "\U0000EA73", // cloud-snow (snowy-rainy)
    "\U0000EB30", // sun (sunny)
    "\U0000EC34", // wind (windy)
    "\U0000F06D"  // windsock (windy-variant)
  };

  return icons;
}


// ==================================================
// Weather icon size
// ==================================================

inline Size get_weather_icon_size(
    display::Display &it,
    display::BaseFont *font
) {
  return get_largest_icon_size(
      it,
      font,
      weather_condition_icons()
  );
}


// ==================================================
// Weather condition → Tabler icon
// ==================================================

struct WeatherIconEntry {
  const char *condition;
  const char *icon;
};

inline const char *weather_icon_for_condition(
    const std::string &condition
) {
  static const WeatherIconEntry entries[] = {
    {"clear-night",     "\U0000ECE7"}, // moon-stars
    {"cloudy",          "\U0000EA76"}, // cloud
    {"fog",             "\U0000ECD9"}, // cloud-fog
    {"hail",            "\U0000EE92"}, // grain
    {"lightning",       "\U0000F84B"}, // cloud-bolt
    {"lightning-rainy", "\U0000EA74"}, // cloud-storm
    {"partlycloudy",    "\U0000EFAA"}, // haze
    {"pouring",         "\U0000FC12"}, // droplets
    {"rainy",           "\U0000EA72"}, // cloud-rain
    {"snowy",           "\U0000EC0B"}, // snowflake
    {"snowy-rainy",     "\U0000EA73"}, // cloud-snow
    {"sunny",           "\U0000EB30"}, // sun
    {"windy",           "\U0000EC34"}, // wind
    {"windy-variant",   "\U0000F06D"}  // windsock
  };

  for (const WeatherIconEntry &entry : entries) {
    if (condition == entry.condition) {
      return entry.icon;
    }
  }

  // Fallback
  return "\U0000EA76";
}


// ==================================================
// Forecast data
// ==================================================

struct ForecastSlot {
  std::string time;
  std::string condition;
  float temperature;
  // NAN while the forecast entry carried no such
  // field — unknown, distinct from a genuine 0 %
  // chance of rain
  float precipitation_probability;
  // Precipitation amount in mm for the slot's hour,
  // shown when the provider serves no probability
  // (e.g. Open-Meteo). NAN while the forecast entry
  // carried no such field
  float precipitation = NAN;
  // UV index of the slot; slot 0 (the current hour)
  // doubles as the "current" UV value. NAN while the
  // forecast entry carried no uv_index
  float uv_index;
  // Humidity and wind speed (in the entity's unit) of
  // the slot; only slot 0 is used, as the fallback for
  // the corresponding live attributes before those
  // have arrived. NAN while the forecast entry
  // carried no such field
  float humidity;
  float wind_speed;
  // Hours ahead of the fetch time this slot's forecast
  // is for. Emitted by the fetch template itself (an
  // "hours_ahead" field next to the provider data), so
  // the strip can select a slot grid by offset — the
  // split layout shows the 3-hour grid, the wide
  // no-calendar layout the 2-hour one, both from the
  // same union fetch. -1 while unset
  int hours_ahead = -1;
};

// Forecast slots, filled by fetch_hourly_forecast in the
// YAML. Lives here as a plain C++ global because ESPHome
// generates globals: storage before including this file,
// so a custom type cannot be used in a globals: entry.
inline std::vector<ForecastSlot> forecast_slots;

// Time of the last successful forecast refresh
// ("--:--" until then), set by fetch_hourly_forecast
inline std::string last_refresh_time = "--:--";

// Normalizes the zero bucket for temperature rendering:
// a value that rounds to zero draws unsigned ("0°"), never
// the "-0" printf produces for values in (-0.5, 0). The
// artifact shows up around the freezing point, where the
// provider serves tenths (met.no) and the °F conversion can
// land at -0.0x. Values outside the [-0.5, 0.5) bucket pass
// through untouched, so every other rendering (including
// printf's .5 ties) stays pixel-identical. Formatting layer
// only — the underlying values stay honest for the
// feels-like math, the °F conversion and the exposed
// sensors. Every temperature field renders integer
// ("%.0f"); a future one-decimal field ("%.1f") would need
// its bucket edge lowered to 0.05
inline float display_temperature(float value) {
  if (value >= -0.5f && value < 0.5f) {
    return 0.0f;
  }
  return value;
}

// Records the refresh time with the date in the
// same format as the calendar day headers,
// e.g. "Tuesday, Oct 12, 14:32"
inline void set_last_refresh(
    const esphome::ESPTime &now
) {
  // ESPTime day_of_week is 1 = Sunday .. 7 =
  // Saturday; weekday_name expects ISO 1 = Monday
  // .. 7 = Sunday
  const int weekday =
      now.day_of_week == 1 ? 7 : now.day_of_week - 1;

  char buffer[32];

  snprintf(
      buffer,
      sizeof(buffer),
      "%s %d. %s %02d:%02d",
      weekday_name(weekday),
      now.day_of_month,
      month_name(now.month),
      now.hour,
      now.minute
  );

  last_refresh_time = buffer;
}

// Today's low/high temperatures from the daily
// forecast, set by fetch_hourly_forecast in the YAML
inline float daily_low = NAN;
inline float daily_high = NAN;

// Today's max UV index from the daily forecast; NAN
// while the forecast entry carries no uv_index
// (Met.no provides it only ~4 days ahead — always
// including today's entry)
inline float daily_uv_max = NAN;


// ==================================================
// Feels like temperature
// ==================================================

// Multiplier from the weather entity's wind speed
// unit to kmh; the unit depends on the Home
// Assistant unit system (kmh in metric, mph in US
// customary). An unknown or not-yet-arrived unit is
// treated as kmh, the metric default
inline float wind_unit_factor() {
  const std::string &unit =
      id(met_wind_speed_unit).state;

  if (unit == "m/s") {
    return 3.6f;
  }

  if (unit == "mph") {
    return 1.609344f;
  }

  return 1.0f;
}

// Live wind speed normalized to kmh
inline float wind_speed_kmh() {
  const float speed = id(met_wind_speed).state;

  if (isnan(speed)) {
    return NAN;
  }

  return speed * wind_unit_factor();
}

// True for the °F unit string; used for the initial
// value of the temp_is_fahrenheit global. A strcmp,
// not a literal == literal comparison — comparing
// two string literals has unspecified results (and
// GCC rightly warns about it)
inline bool temp_unit_is_f(const char *unit) {
  return strcmp(unit, "°F") == 0;
}

// True while the weather entity reports temperatures
// in °F. Mirrors its temperature_unit attribute via
// the met_temperature_unit text sensor; the metric
// default applies until that attribute has arrived
// (the same brief post-boot window as the wind unit)
inline bool temperature_is_fahrenheit() {
  return id(temp_is_fahrenheit);
}

// Entity-unit temperature to °C, the unit the feels
// like formulas are expressed in
inline float temp_entity_to_c(float temp) {
  if (isnan(temp)) {
    return NAN;
  }

  return temperature_is_fahrenheit()
      ? (temp - 32.0f) * (5.0f / 9.0f)
      : temp;
}

// °C back to the entity's unit for display
inline float temp_c_to_entity(float temp) {
  if (isnan(temp)) {
    return NAN;
  }

  return temperature_is_fahrenheit()
      ? temp * (9.0f / 5.0f) + 32.0f
      : temp;
}

// Unit suffix for temperature text on the display
inline const char *temperature_unit_suffix() {
  return temperature_is_fahrenheit() ? "°F" : "°C";
}

// Whether values the provider does not serve are
// hidden (rows collapse) instead of drawn as
// placeholders; set via the hide_missing substitution
inline bool hide_missing_fields() {
  return id(display_hide_missing);
}

// Apparent temperature from the two commonly used
// approximations: the Environment Canada wind chill
// formula for T <= 10 °C with wind >= 4.8 kmh, and
// the Rothfusz heat index regression for
// T >= 27 °C with humidity >= 40 %. In between (or
// with an input missing) it falls back to the air
// temperature, where neither effect is significant
inline float feels_like_from(
    float temp,
    float humidity,
    float wind_kmh
) {
  if (isnan(temp)) {
    return NAN;
  }

  const float wind = wind_kmh;

  // Environment Canada wind chill, metric form
  if (
      temp <= 10.0f &&
      !isnan(wind) &&
      wind >= 4.8f
  ) {
    const float v = powf(wind, 0.16f);

    return 13.12f +
        0.6215f * temp -
        11.37f * v +
        0.3965f * temp * v;
  }

  // Rothfusz heat index (humidity in % RH)
  if (
      temp >= 27.0f &&
      !isnan(humidity) &&
      humidity >= 40.0f
  ) {
    return -8.78469475556f +
        1.61139411f * temp +
        2.33854883889f * humidity -
        0.14611605f * temp * humidity -
        0.012308094f * temp * temp -
        0.0164248277778f * humidity * humidity +
        0.002211732f * temp * temp * humidity +
        0.00072546f * temp * humidity * humidity -
        0.000003582f *
            temp * temp * humidity * humidity;
  }

  return temp;
}

// Feels like from entity-unit inputs, in the entity's
// unit: converted to °C for the formulas above and
// back for the result, so no °F-native formula
// variants are needed
inline float feels_like_entity(
    float temp,
    float humidity,
    float wind_kmh
) {
  return temp_c_to_entity(
      feels_like_from(
          temp_entity_to_c(temp),
          humidity,
          wind_kmh
      )
  );
}

// Feels like from the live entity attributes; the
// display additionally falls back to a computation
// from the first hourly forecast slot while the
// attributes have not arrived yet
inline float feels_like_temperature() {
  return feels_like_entity(
      id(met_temperature).state,
      id(met_humidity).state,
      wind_speed_kmh()
  );
}


// ==================================================
// Current weather
// ==================================================

inline int draw_current_weather(
    display::Display &it,
    int box_x,
    int box_y,
    int box_width
) {
  constexpr int PANEL_PADDING = 8;
  constexpr int SECTION_GAP = 10;
  constexpr int ROW_PADDING = 5;
  constexpr int EDGE_MARGIN = 30;


  // ------------------------------------------------
  // Current values: the live entity attributes once
  // they have arrived, otherwise the first hourly
  // forecast slot (the current hour). The attribute
  // pushes are not tied to the refresh cycle and can
  // lag behind the first fetch-based redraws after
  // boot; the fetched slot fills the whole panel
  // from the very first successful refresh instead.
  //
  // Demo mode: the canned slot 0 IS the current values —
  // the live attributes are ignored, so no real data
  // leaks into the demo layout when HA happens to be
  // connected, and demo_missing blanks the current
  // rows like any other field
  // ------------------------------------------------

  const bool have_slots = !forecast_slots.empty();

  const ForecastSlot *const slot0 =
      have_slots ? &forecast_slots.front() : nullptr;

  const bool demo = id(demo_mode_enabled);

  const float current_temperature =
      demo
          ? (slot0 ? slot0->temperature : NAN)
          : (!isnan(id(met_temperature).state)
                 ? id(met_temperature).state
                 : (slot0 ? slot0->temperature : NAN));

  const float current_humidity =
      demo
          ? (slot0 ? slot0->humidity : NAN)
          : (!isnan(id(met_humidity).state)
                 ? id(met_humidity).state
                 : (slot0 ? slot0->humidity : NAN));

  const float current_wind =
      demo
          ? (slot0 ? slot0->wind_speed : NAN)
          : (!isnan(id(met_wind_speed).state)
                 ? id(met_wind_speed).state
                 : (slot0 ? slot0->wind_speed : NAN));

  const std::string current_condition =
      demo
          ? (slot0 ? slot0->condition : "")
          : (!id(met_condition).state.empty()
                 ? id(met_condition).state
                 : (slot0 ? slot0->condition : ""));

  const float current_feels_like =
      demo
          ? feels_like_entity(
                current_temperature,
                current_humidity,
                isnan(current_wind)
                    ? NAN
                    : current_wind * wind_unit_factor())
          : (!isnan(id(met_feels_like).state)
                 ? id(met_feels_like).state
                 : feels_like_entity(
                       current_temperature,
                       current_humidity,
                       isnan(current_wind)
                           ? NAN
                           : current_wind * wind_unit_factor()));

  // Display unit for wind: the entity's unit, or the
  // metric default before it has arrived (the demo data
  // is in kmh, matching the default)
  const std::string wind_unit =
      id(met_wind_speed_unit).state.empty()
          ? "kmh"
          : id(met_wind_speed_unit).state;


  // ------------------------------------------------
  // Measure the fonts, so the layout follows the
  // font sizes defined in the YAML
  // ------------------------------------------------

  const Size icon_size =
      get_weather_icon_size(
          it,
          &id(weather_icon_large)
      );

  // Formatted current temperature; measured so the
  // layout follows its actual width
  char temperature_text[8];
  char temperature_digits[8];

  if (isnan(current_temperature)) {
    snprintf(
        temperature_text,
        sizeof(temperature_text),
        "--°"
    );
    snprintf(
        temperature_digits,
        sizeof(temperature_digits),
        "--"
    );
  } else {
    snprintf(
        temperature_text,
        sizeof(temperature_text),
        "%.0f°",
        display_temperature(current_temperature)
    );
    snprintf(
        temperature_digits,
        sizeof(temperature_digits),
        "%.0f",
        display_temperature(current_temperature)
    );
  }

  const Size temperature_size =
      measure_text(
          it,
          temperature_text,
          &id(Montserrat_large)
      );

  const Size row_icon_size =
      get_largest_icon_size(
          it,
          &id(font_tabler_small),
          {
              "\U0000EA97", // droplet (humidity)
              "\U0000EC34", // wind (wind speed)
              "\U0000EC2E", // hand-stop (feels like)
              "\U0000F239"  // sunglasses (UV)
          }
      );

  const Size row_text_size =
      measure_text(
          it,
          "00.0 kmh",
          &id(Inter_medium)
      );

  const int row_height =
      std::max(
          row_icon_size.height,
          row_text_size.height
      ) +
      ROW_PADDING;


  // ------------------------------------------------
  // Layout: anchored at the right edge — weather
  // icon group first, then the temperature group
  // to its left. A wider (negative) temperature
  // grows into the free space on the left instead
  // of squeezing the gap between the groups
  // ------------------------------------------------

  constexpr int GROUP_GAP = 30;

  const int icon_group_width =
      icon_size.width + 2 * PANEL_PADDING;

  const int icon_group_x =
      box_x + box_width - EDGE_MARGIN - icon_group_width;

  const int icon_center_x =
      icon_group_x + icon_group_width / 2;

  const int temperature_right_x =
      icon_group_x - GROUP_GAP;

  const int temperature_left_x =
      std::max(
          box_x + PANEL_PADDING,
          temperature_right_x - temperature_size.width
      );

  const char *weather_icon =
      weather_icon_for_condition(
          current_condition
      );

  // Measured before drawing: the row grid below is
  // anchored at the drawn icon's bottom edge, not at
  // the largest possible icon, so the gap below the
  // icon is the same for every condition
  const Size drawn_icon_size =
      measure_text(
          it,
          weather_icon,
          &id(weather_icon_large)
      );

  const int icon_y = box_y + PANEL_PADDING;

  // ------------------------------------------------
  // Shared row grid: both columns' first row (low/
  // high left, humidity right) starts one section gap
  // below the taller of the drawn weather icon and
  // the big temperature, and the temperature ends on
  // that same bottom line. The rows of the two
  // columns therefore line up for every condition
  // and temperature width, instead of each column
  // spacing from its own object above
  // ------------------------------------------------

  const int rows_y =
      std::max(
          icon_y + drawn_icon_size.height,
          box_y + PANEL_PADDING +
              temperature_size.height
      ) +
      SECTION_GAP;

  const int humidity_y = rows_y;

  const int wind_y = rows_y + row_height;

  const int content_height =
      wind_y + row_height - box_y;

  it.printf(
      icon_center_x,
      icon_y,
      &id(weather_icon_large),
      display::TextAlign::TOP_CENTER,
      "%s",
      weather_icon
  );

  // Left edge of the drawn icon, to visually
  // align the rows underneath with it
  const int icon_left_x =
      icon_center_x - drawn_icon_size.width / 2;


  // ------------------------------------------------
  // Humidity; hidden entirely (auto-hide mode) while
  // no value has arrived. Low/high and feels like
  // anchor to the shared row grid, so hiding this
  // pair leaves the grid — and with it the row
  // alignment — untouched
  // ------------------------------------------------

  const bool show_humidity =
      !hide_missing_fields() ||
      !isnan(current_humidity);

  char humidity_text[8];

  if (isnan(current_humidity)) {
    snprintf(
        humidity_text,
        sizeof(humidity_text),
        "-- %%"
    );
  } else {
    snprintf(
        humidity_text,
        sizeof(humidity_text),
        "%.0f %%",
        current_humidity
    );
  }

  if (show_humidity) {
    draw_icon_text_pair(
        it,
        icon_left_x,
        humidity_y,
        "\U0000EA97", // droplet (humidity)
        &id(font_tabler_small),
        humidity_text,
        &id(Inter_medium),
        id(icon_value_gap),
        false
    );
  }


  // ------------------------------------------------
  // Wind speed; hidden entirely (auto-hide mode)
  // while no value has arrived
  // ------------------------------------------------

  const bool show_wind =
      !hide_missing_fields() ||
      !isnan(current_wind);

  char wind_text[24];

  if (isnan(current_wind)) {
    snprintf(
        wind_text,
        sizeof(wind_text),
        "--"
    );
  } else {
    snprintf(
        wind_text,
        sizeof(wind_text),
        "%.1f %s",
        current_wind,
        wind_unit.c_str()
    );
  }

  if (show_wind) {
    draw_icon_text_pair(
        it,
        icon_left_x,
        wind_y,
        "\U0000EC34", // wind (wind speed)
        &id(font_tabler_small),
        wind_text,
        &id(Inter_medium),
        id(icon_value_gap),
        false
    );
  }


  // ------------------------------------------------
  // Left group: current temperature with today's
  // low/high, feels like, and UV index
  // ------------------------------------------------

  const Size digits_size =
      measure_text(
          it,
          temperature_digits,
          &id(Montserrat_large)
      );

  // Optical center of the number: the trailing
  // degree sign is insignificant next to the huge
  // digits, so the low/high row is centered on
  // the digits instead of the full string
  const int temperature_optical_center_x =
      temperature_left_x + digits_size.width / 2;

  char low_text[8];
  char high_text[8];

  if (isnan(daily_low)) {
    snprintf(
        low_text,
        sizeof(low_text),
        "--°"
    );
  } else {
    snprintf(
        low_text,
        sizeof(low_text),
        "%.0f°",
        display_temperature(daily_low)
    );
  }

  if (isnan(daily_high)) {
    snprintf(
        high_text,
        sizeof(high_text),
        "--°"
    );
  } else {
    snprintf(
        high_text,
        sizeof(high_text),
        "%.0f°",
        display_temperature(daily_high)
    );
  }

  const Size arrow_size =
      get_largest_icon_size(
          it,
          &id(font_tabler_small),
          {
              "\U0000EA16", // arrow-down
              "\U0000EA25"  // arrow-up
          }
      );

  const Size low_text_size =
      measure_text(
          it,
          low_text,
          &id(Inter_medium)
      );

  const Size high_text_size =
      measure_text(
          it,
          high_text,
          &id(Inter_medium)
      );

  constexpr int LOWHIGH_GAP = 10;

  const int pair_width_low =
      arrow_size.width + id(icon_value_gap) +
      low_text_size.width;

  const int pair_width_high =
      arrow_size.width + id(icon_value_gap) +
      high_text_size.width;

  // The big temperature ends one section gap above
  // the shared row grid, on the same bottom line as
  // the drawn weather icon
  const int temperature_top_y =
      rows_y - SECTION_GAP - temperature_size.height;

  it.print(
      temperature_left_x,
      temperature_top_y,
      &id(Montserrat_large),
      display::TextAlign::TOP_LEFT,
      temperature_text
  );

  // First grid row, in line with the humidity row
  // on the right
  const int lowhigh_y = rows_y;

  const int lowhigh_x =
      temperature_optical_center_x -
      (pair_width_low + LOWHIGH_GAP + pair_width_high) / 2;

  draw_icon_text_pair(
      it,
      lowhigh_x,
      lowhigh_y,
      "\U0000EA16", // arrow-down (low)
      &id(font_tabler_small),
      low_text,
      &id(Inter_medium),
      id(icon_value_gap),
      false
  );

  draw_icon_text_pair(
      it,
      lowhigh_x + pair_width_low + LOWHIGH_GAP,
      lowhigh_y,
      "\U0000EA25", // arrow-up (high)
      &id(font_tabler_small),
      high_text,
      &id(Inter_medium),
      id(icon_value_gap),
      false
  );


  // ------------------------------------------------
  // Feels like and UV index, side by side in one
  // row centered under the low/high pair
  // ------------------------------------------------

  char feels_text[12];

  if (isnan(current_feels_like)) {
    snprintf(
        feels_text,
        sizeof(feels_text),
        "--%s",
        temperature_unit_suffix()
    );
  } else {
    snprintf(
        feels_text,
        sizeof(feels_text),
        "%.0f%s",
        display_temperature(current_feels_like),
        temperature_unit_suffix()
    );
  }

  // UV as "now/max" in one text: the current value
  // from the first hourly forecast slot (the current
  // hour) and the day's max from the daily forecast,
  // so both arrive with the same refresh cycle instead
  // of depending on the separately pushed live
  // attribute, which can lag the first redraws
  char uv_text[16];

  const float uv_now =
      forecast_slots.empty()
          ? NAN
          : forecast_slots.front().uv_index;

  if (isnan(uv_now) && isnan(daily_uv_max)) {
    snprintf(
        uv_text,
        sizeof(uv_text),
        "--"
    );
  } else if (isnan(daily_uv_max)) {
    snprintf(
        uv_text,
        sizeof(uv_text),
        "%.1f",
        uv_now
    );
  } else if (isnan(uv_now)) {
    snprintf(
        uv_text,
        sizeof(uv_text),
        "--/%.1f",
        daily_uv_max
    );
  } else {
    snprintf(
        uv_text,
        sizeof(uv_text),
        "%.1f/%.1f",
        uv_now,
        daily_uv_max
    );
  }

  const Size feels_icon_size =
      measure_text(
          it,
          "\U0000EC2E", // hand-stop (feels like)
          &id(font_tabler_small)
      );

  const Size uv_icon_size =
      measure_text(
          it,
          "\U0000F239", // sunglasses (UV)
          &id(font_tabler_small)
      );

  const Size feels_text_size =
      measure_text(
          it,
          feels_text,
          &id(Inter_medium)
      );

  const Size uv_text_size =
      measure_text(
          it,
          uv_text,
          &id(Inter_medium)
      );

  const int feels_pair_width =
      feels_icon_size.width + id(icon_value_gap) +
      feels_text_size.width;

  const int uv_pair_width =
      uv_icon_size.width + id(icon_value_gap) +
      uv_text_size.width;

  // UV hidden entirely (auto-hide mode) while neither
  // the current value nor the day's max is known;
  // feels like stays as the row's only pair then
  const bool show_uv =
      !hide_missing_fields() ||
      !isnan(uv_now) ||
      !isnan(daily_uv_max);

  const int details_row_width =
      show_uv
          ? feels_pair_width +
                LOWHIGH_GAP + uv_pair_width
          : feels_pair_width;

  const int details_y = lowhigh_y + row_height;

  const int details_x =
      temperature_optical_center_x - details_row_width / 2;

  draw_icon_text_pair(
      it,
      details_x,
      details_y,
      "\U0000EC2E", // hand-stop (feels like)
      &id(font_tabler_small),
      feels_text,
      &id(Inter_medium),
      id(icon_value_gap),
      false
  );

  if (show_uv) {
    // The sunglasses glyph is much shorter than its
    // text; center it vertically against the text
    // instead of top-aligning it like the other rows
    const int uv_icon_x =
        details_x + feels_pair_width + LOWHIGH_GAP;

    const int uv_icon_offset_y =
        std::max(
            0,
            (uv_text_size.height - uv_icon_size.height) / 2
        );

    it.printf(
        uv_icon_x,
        details_y + uv_icon_offset_y,
        &id(font_tabler_small),
        display::TextAlign::TOP_LEFT,
        "%s",
        "\U0000F239" // sunglasses (UV)
    );

    it.print(
        uv_icon_x + uv_icon_size.width +
            id(icon_value_gap),
        details_y,
        &id(Inter_medium),
        display::TextAlign::TOP_LEFT,
        uv_text
    );
  }

  return box_y + content_height;
}


// ==================================================
// Hourly forecast (anchored to the given bottom y)
// ==================================================

// The two strip grids, both drawn from the same union
// fetch (the layout switch is runtime — a quiet week
// releases the calendar half — so the firmware gathers
// the slots either grid may need and selects by offset
// at draw time): the split column keeps four 3-hour
// slots, the wide no-calendar layout doubles to eight
// 2-hour slots covering a ~16 h awake window
constexpr int STRIP_GRID_COLUMN[] = {0, 3, 6, 9};
constexpr int STRIP_GRID_COLUMN_COUNT = 4;
constexpr int STRIP_GRID_FULL[] = {0, 2, 4, 6, 8, 10, 12, 14};
constexpr int STRIP_GRID_FULL_COUNT = 8;

inline void draw_hourly_forecast(
    display::Display &it,
    int x,
    int bottom_y,
    int width,
    const int *hours_ahead,
    int hours_ahead_count
) {
  constexpr int ROW_GAP = 4;

  const std::vector<ForecastSlot> &slots =
      forecast_slots;

  if (slots.empty()) {
    return;
  }

  // The slots this grid shows, selected by hour offset
  // in the grid's order. A slot the fetch never
  // returned (a provider serving a shorter forecast) is
  // skipped, leaving fewer, wider columns
  std::vector<const ForecastSlot *> shown;

  for (int k = 0; k < hours_ahead_count; k++) {
    for (const ForecastSlot &slot : slots) {
      if (slot.hours_ahead == hours_ahead[k]) {
        shown.push_back(&slot);
        break;
      }
    }
  }

  if (shown.empty()) {
    return;
  }


  // ------------------------------------------------
  // Measure the fonts, so the layout follows the
  // font sizes defined in the YAML
  // ------------------------------------------------

  const Size time_size =
      measure_text(
          it,
          "00:00",
          &id(Inter_medium)
      );

  const Size icon_size =
      get_weather_icon_size(
          it,
          &id(font_tabler_medium)
      );

  const Size temperature_size =
      measure_text(
          it,
          // Probe with the actual unit suffix: °F can
          // be wider than °C in Inter
          (std::string("00") + temperature_unit_suffix())
              .c_str(),
          &id(Inter_medium)
      );

  const Size precipitation_icon_size =
      measure_text(
          it,
          "\U0000EBF1", // umbrella
          &id(font_tabler_small)
      );

  const Size precipitation_text_size =
      measure_text(
          it,
          "100 %",
          &id(Inter_medium)
      );

  const int precipitation_height =
      std::max(
          precipitation_icon_size.height,
          precipitation_text_size.height
      );

  // The precipitation rows are hidden entirely
  // (auto-hide mode) when no slot serves the field.
  // All slots share one row grid, so the decision is
  // made for the whole strip: a lone missing value
  // keeps the row with a placeholder for that slot.
  // Only the slots this grid shows count, not the
  // whole union fetch
  const bool show_precipitation =
      !hide_missing_fields() ||
      std::any_of(
          shown.begin(),
          shown.end(),
          [](const ForecastSlot *slot) {
            return !isnan(
                       slot->precipitation_probability
                   ) ||
                   !isnan(slot->precipitation);
          }
      );

  const int total_height =
      time_size.height + ROW_GAP +
      icon_size.height + ROW_GAP +
      temperature_size.height +
      (show_precipitation
           ? ROW_GAP + precipitation_height
           : 0);

  const int time_y = bottom_y - total_height;
  const int icon_y =
      time_y + time_size.height + ROW_GAP;
  const int temperature_y =
      icon_y + icon_size.height + ROW_GAP;
  const int precipitation_y =
      temperature_y + temperature_size.height + ROW_GAP;

  const int column_width =
      width / static_cast<int>(shown.size());

  for (size_t i = 0; i < shown.size(); i++) {
    const ForecastSlot &slot = *shown[i];

    const int center_x =
        x + static_cast<int>(i) * column_width +
        column_width / 2;

    // Time
    it.print(
        center_x,
        time_y,
        &id(Inter_medium),
        display::TextAlign::TOP_CENTER,
        slot.time.c_str()
    );

    // Weather icon
    it.printf(
        center_x,
        icon_y,
        &id(font_tabler_medium),
        display::TextAlign::TOP_CENTER,
        "%s",
        weather_icon_for_condition(slot.condition)
    );

    // Temperature
    char temperature_text[8];

    if (isnan(slot.temperature)) {
      snprintf(
          temperature_text,
          sizeof(temperature_text),
          "--.-%s",
          temperature_unit_suffix()
      );
    } else {
      snprintf(
          temperature_text,
          sizeof(temperature_text),
          "%.0f%s",
          display_temperature(slot.temperature),
          temperature_unit_suffix()
      );
    }

    it.print(
        center_x,
        temperature_y,
        &id(Inter_medium),
        display::TextAlign::TOP_CENTER,
        temperature_text
    );

    // Precipitation probability
    if (show_precipitation) {
      char probability_text[12];

      if (!isnan(slot.precipitation_probability)) {
        snprintf(
            probability_text,
            sizeof(probability_text),
            "%.0f %%",
            slot.precipitation_probability
        );
      } else if (!isnan(slot.precipitation)) {
        // Amount in mm: one decimal below 10 mm
        // (0.5 mm), integer above
        snprintf(
            probability_text,
            sizeof(probability_text),
            slot.precipitation < 10.0f
                ? "%.1f"
                : "%.0f",
            slot.precipitation
        );
      } else {
        snprintf(
            probability_text,
            sizeof(probability_text),
            "-- %%"
        );
      }

      draw_icon_text_pair(
          it,
          center_x,
          precipitation_y,
          "\U0000EBF1", // umbrella
          &id(font_tabler_small),
          probability_text,
          &id(Inter_medium)
      );
    }
  }
}


// ==================================================
// Last refresh indicator (for the header bar)
// ==================================================

inline void draw_last_refresh(
    display::Display &it,
    int x,
    int bar_y,
    int bar_height
) {
  const Size icon_size =
      measure_text(
          it,
          "\U0000EB13",
          &id(font_tabler_small)
      );

  const Size text_size =
      measure_text(
          it,
          last_refresh_time.c_str(),
          &id(Inter_medium)
      );

  const int row_height =
      std::max(
          icon_size.height,
          text_size.height
      );

  const int y =
      bar_y + (bar_height - row_height) / 2;

  draw_icon_text_pair(
      it,
      x,
      y,
      "\U0000EB13", // refresh
      &id(font_tabler_small),
      last_refresh_time.c_str(),
      &id(Inter_medium),
      id(icon_value_gap),
      false
  );
}


// ==================================================
// Indoor climate (header bar)
// ==================================================

// The header center while no status text is set (the
// systems-OK case): the on-board SHT4x temperature and
// humidity, drawn like the header's other icon+text
// groups and centered in the same span the title would
// use. Drawn only once at least one reading has
// arrived — until then the center stays empty, no
// placeholders
inline void draw_header_climate(
    display::Display &it,
    int left_x,
    int right_x,
    int bar_y,
    int bar_height
) {
  const float temperature =
      id(indoor_temperature).state;

  const float humidity =
      id(indoor_humidity).state;

  if (isnan(temperature) && isnan(humidity)) {
    return;
  }

  // The SHT4x reports °C; the display follows the
  // weather entity's unit like every other
  // temperature on the dashboard
  char temperature_text[10];

  if (isnan(temperature)) {
    snprintf(
        temperature_text,
        sizeof(temperature_text),
        "--%s",
        temperature_unit_suffix()
    );
  } else {
    snprintf(
        temperature_text,
        sizeof(temperature_text),
        "%.0f%s",
        display_temperature(
            temp_c_to_entity(temperature)
        ),
        temperature_unit_suffix()
    );
  }

  char humidity_text[8];

  if (isnan(humidity)) {
    snprintf(
        humidity_text,
        sizeof(humidity_text),
        "-- %%"
    );
  } else {
    snprintf(
        humidity_text,
        sizeof(humidity_text),
        "%.0f %%",
        humidity
    );
  }

  const Size temperature_icon_size =
      measure_text(
          it,
          "\U0000EF67", // thermometer
          &id(font_tabler_small)
      );

  const Size temperature_text_size =
      measure_text(
          it,
          temperature_text,
          &id(Inter_medium)
      );

  const Size humidity_icon_size =
      measure_text(
          it,
          "\U0000EA97", // droplet (humidity)
          &id(font_tabler_small)
      );

  const Size humidity_text_size =
      measure_text(
          it,
          humidity_text,
          &id(Inter_medium)
      );

  // Icon↔text gap: the global icon_value_gap setting
  // (GROUP_GAP between the two pairs stays local)
  const int PAIR_GAP = id(icon_value_gap);
  constexpr int GROUP_GAP = 18; // between the two pairs

  const int temperature_pair_width =
      temperature_icon_size.width + PAIR_GAP +
      temperature_text_size.width;

  const int humidity_pair_width =
      humidity_icon_size.width + PAIR_GAP +
      humidity_text_size.width;

  const int total_width =
      temperature_pair_width + GROUP_GAP +
      humidity_pair_width;

  const int row_height =
      std::max(
          std::max(
              temperature_icon_size.height,
              temperature_text_size.height
          ),
          std::max(
              humidity_icon_size.height,
              humidity_text_size.height
          )
      );

  const int y =
      bar_y + (bar_height - row_height) / 2;

  const int start_x =
      left_x +
      (right_x - left_x - total_width) / 2;

  draw_icon_text_pair(
      it,
      start_x,
      y,
      "\U0000EF67", // thermometer
      &id(font_tabler_small),
      temperature_text,
      &id(Inter_medium),
      PAIR_GAP,
      false
  );

  draw_icon_text_pair(
      it,
      start_x + temperature_pair_width + GROUP_GAP,
      y,
      "\U0000EA97", // droplet (humidity)
      &id(font_tabler_small),
      humidity_text,
      &id(Inter_medium),
      PAIR_GAP,
      false
  );
}


// ==================================================
// Shared header bar
// ==================================================

// The header bar every page draws: last-refresh
// indicator left, battery level right, and centered
// between them the given title — or, while the title
// is empty (systems OK), the on-board SHT4x climate
// readings. Extracted from the display lambda so the
// heating page renders the identical header instead
// of a diverging copy; the dashboard lambda keeps
// only its content geometry
inline void draw_header_bar(
    display::Display &it,
    const std::string &title
) {
  const int W = it.get_width();
  const int H = it.get_height();

  constexpr int MARGIN = 5;
  constexpr int HEADER_INSET = 15;

  const int HEADER_HEIGHT = H * 12 / 100;

  // Center the title between the refresh indicator
  // and the battery icon rather than across the full
  // width, so its side gaps stay balanced
  const Size refresh_icon_size =
      measure_text(
          it,
          "\U0000EB13",
          &id(font_tabler_small)
      );

  const Size refresh_text_size =
      measure_text(
          it,
          last_refresh_time.c_str(),
          &id(Inter_medium)
      );

  const int refresh_width =
      refresh_icon_size.width + id(icon_value_gap) +
      refresh_text_size.width;

  const int battery_width =
      battery_status_width(it);

  const int title_left =
      MARGIN + HEADER_INSET +
      refresh_width + 12;

  const int title_right =
      W - MARGIN - HEADER_INSET -
      battery_width - 12;

  const int title_max_width =
      title_right - title_left;

  if (title.empty()) {
    // Systems OK: no status text — the header
    // center shows the on-board SHT4x readings
    // instead, centered in the same span the
    // title would use
    draw_header_climate(
        it,
        title_left,
        title_right,
        MARGIN,
        HEADER_HEIGHT
    );
  } else {
    const std::string fitted =
        fit_text(
            it,
            title,
            &id(Inter_medium),
            title_max_width
        );

    it.print(
        (title_left + title_right) / 2,
        MARGIN + HEADER_HEIGHT / 2,
        &id(Inter_medium),
        display::TextAlign::CENTER,
        fitted.c_str()
    );
  }

  draw_last_refresh(
      it,
      MARGIN + HEADER_INSET,
      MARGIN,
      HEADER_HEIGHT
  );

  // Battery level in the top right corner;
  // hidden while at 100%
  draw_battery_status(
      it,
      W - MARGIN - HEADER_INSET,
      MARGIN,
      HEADER_HEIGHT
  );
}
