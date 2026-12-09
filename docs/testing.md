# Test plan

How to verify the dashboard's display paths — most scenarios need
no Home Assistant wiring at all thanks to demo mode. Scenario 1 is
the known-good reference; work down the matrix after any layout or
unit-handling change.

## Demo mode

Set `demo_mode: 'true'` in the substitutions, flash, and the display
fills from canned data (`demo_helpers.h`): 4 hourly slots, today's
low/high/max UV, five calendar events spread over four days, and four
canned thermostats for the heating page.
No `weather.*` entity, calendar, or API connection is needed — the
fetch cycle is bypassed entirely (its tickets and watchdog are unused
on this path). The `temperature_unit` substitution decides whether
the demo values read as °C or °F.

## Test matrix

| # | Scenario | Config | Expected |
|---|---|---|---|
| 1 | Reference | defaults (Met.no, °C, two calendars) | Known-good layout; every row populated; rows aligned across panels |
| 2 | Demo, no HA | `demo_mode: 'true'` | Full layout from canned data; header shows the canned status (`demo_status`); battery shows real level (ADC works standalone) |
| 2b | Demo, missing fields | `demo_mode: 'true'` + `demo_missing: 'uv,humidity,wind,low,high,uvmax,precipitation'` | The named fields are blank; with `hide_missing: 'true'` their rows collapse (dynamic layout), with `'false'` they show `--` placeholders — selective gaps without any HA wiring, unlike scenario 6 (a nonexistent entity blanks everything at once). Exceptions: the current temperature/icon are not blankable (not in the field list), feels-like degrades to the temperature when its inputs are blank (no formula applies in the 10–27° band), and the low/high row always renders (`--°`) as the row grid's spine |
| 2c | Demo, no calendars | `demo_mode: 'true'` + `demo_missing: 'calendars'` | Calendar panel absent; weather fills the full content width (aligned with the header box), current-weather group centered, hourly strip showing all eight 2-hour slots (same as all calendars disabled — or a genuinely quiet week — in production) |
| 3 | Demo, °F | `demo_mode: 'true'` + `temperature_unit: '°F'` | °F suffixes everywhere; feels-like plausible as a °F wind chill (demo values are treated as °F) |
| 3b | Substitution/entity unit mismatch | `temperature_unit: '°F'` with a °C entity (or vice versa) | Boot frame renders in the substitution's unit; once the entity's `temperature_unit` attribute arrives, the next redraw corrects values to the entity's unit — the attribute always wins over the substitution. Only the exposed Feels Like sensor's unit label keeps the wrong unit until the substitution matches. Validated (involuntarily) alongside scenario 3 |
| 4 | Real °F | HA unit system → US customary (Settings → System → General), wait for the weather entity to switch, refresh | °F suffixes; wind in mph; feels-like in °F; low/high in °F. Also exercises the mph → kmh normalization |
| 5 | No calendars | `calendar_1_enabled`/`calendar_2_enabled` → `'false'` | Weather panel across the full content width, current-weather group centered, hourly strip showing all eight 2-hour slots, no right panel; log shows no calendar fetch tickets |
| 6 | Missing weather entity | `weather_entity: weather.does_not_exist` | One fetch error log per cycle (expected); core placeholders (`--°`); humidity/wind/UV rows hidden (`hide_missing: 'true'`); hourly strip absent; calendar unaffected; display still redraws |
| 6b | Missing fields, placeholder mode | as 6, `hide_missing: 'false'` | Same, but `--` placeholder rows drawn instead of collapsing |
| 7 | Missing calendar entity | `calendar_1_entity: calendar.does_not_exist` (enabled) | One fetch error log per cycle; other calendar still fills the panel; the split layout is kept (a failed fetch is not a quiet week) |
| 7b | All calendar fetches failing | both calendar entities → nonexistent (enabled) | Fetch error logs each cycle; the calendar panel stays in place, empty, and the layout does **not** flip to full-width weather — the flip requires a settled cycle where every dispatched calendar answered (the demo loader marks its canned data as settled, so scenario 2c still flips) |
| 8 | HA-set battery timings | create `input_number.e1001_sleep_seconds` (600) and `input_number.e1001_awake_seconds` (45), wait for one wake cycle | One `Sleep cycle set from Home Assistant: 600 s` log line on the wake the states land; the next sleep entry logs `Entering deep sleep for 600 s`; the timer-wake window closes at ~45 s after the anchor. Values re-apply on every wake silently (log on change only) |
| 8b | Clamping | set the sleep helper to 60 (below the floor) | Device logs the raw value and clamps: `Sleep cycle set from Home Assistant: 300 s (raw 60 s, allowed 300-86400)` — the helper's own min/max is not trusted |
| 8c | Missing helpers (default path) | no `input_number.e1001_*` helpers exist | No log lines, no behavior change — the substitution defaults stand; this is every fresh install until the user creates the helpers |
| 9 | Battery row across rapid wakes | run several timer wakes in a row (short sleep cycle) | The battery row renders on every frame: the refresh script forces an ADC read past the bridge settle time, so a wake whose ~5 s first sample was dropped (unsettled bridge, reads ~0 V, filtered) still draws a level. The row stays hidden at 100 % by design |
| 10 | Sub-zero tenths render unsigned | in a scratch demo copy, set a canned temperature (and the feels-like inputs) to -0.4 | Every temperature renders "0" — current, feels-like, low/high, the strip — never "-0"; a value of -0.6 still renders "-1". Formatting-layer only (`display_temperature` in weather_helpers.h): the data, the feels-like math, the °F conversion and the exposed sensors keep the true negative value |
| 11 | Multi-day timed event | a test calendar event Fri 18:00 → Sun 21:00 | Rows under all three day headers: Fri `18:00 -`, Sat `-`, Sun `- 21:00` (boundary times only, ASCII hyphen); the summary on every day. Rows sort with the all-day group on their continuation days |
| 11b | All-day multi-day event + past-start clamp | an all-day event Mon–Wed (source end date is *Thursday* — exclusive), and a timed event started *before* today that ends tomorrow | Rows on Mon/Tue/Wed with no times (the exclusive end must not add a Thursday row); the past-started event appears under **today** as a continuation (`-` or `- HH:MM` if it ends today), never under its past start date |

> **Building the demo variants:** if you keep the demo builds as separate YAML copies (rather than flipping `demo_mode` in place), make sure they do not share the `esphome: name:` with the production build you intend to flash next — ESPHome keys its build directory by the device name, so the variants overwrite each other's binaries, and a stale build cache can then upload the previously built variant's firmware as the other config. Run `esphome clean <config>` (or delete `.esphome/build/<name>/`) before rebuilding a config after another same-name build, and verify the generated `src/main.cpp` (e.g. the `demo_mode_enabled` global's initializer) when in doubt. This bit us on real hardware — a "production" flash that happily rendered canned data.
| 8 | Third/fourth calendar | point `calendar_3_entity` at a real calendar, enable | Events merged into the panel; duplicates of events shared with calendar 1/2 collapse |
| 9 | Boot sequence | power-cycle, watch the first ~60 s | First draw shows placeholders (no data yet); everything filled from the first successful cycle; no `--` lingers past it |
| 10 | Degree symbols | any scenario | Exactly one `°` per temperature value, exactly one unit suffix per row (regression: a doubled `°°` shipped once) |
| 11 | Row alignment per condition | clear-night vs sunny vs cloudy (icon heights differ 74–99 px) | Low/high, feels-like/UV, humidity, wind stay on the shared row grid; left/right panels' rows line up |
| 12 | Watchdog | not routinely testable without a hung fetch | Forced redraw 20 s after a cycle start with tickets outstanding — verify via logs if a fetch ever hangs in practice |
| 13 | Battery saver, powered | device plugged in (saver is on by default) | Never sleeps (External Power sensor on); everything behaves as before — a wall-powered dashboard should not notice the saver at all |
| 14 | Battery saver, on battery | unplugged (saver is on by default) | Refresh cycle completes, device sleeps after the 30 s window; wakes every ~15 min and redraws; HA sees it offline between wakes; image persists on the e-ink |
| 15 | Button wake | press any button while asleep | Device wakes; `Wake button press pending replay` logs when HA's states arrive, then a tick later `Replaying button press(es)` fires the matching type on the "E1001 Buttons" event entity — HA's *Event received* automation trigger (with the type) fires, the entity's timestamp updates; then the refresh + the longer interactive window. The old binary-sensor entities are gone (internal); rewiring note: use the Event received trigger, not a state trigger on the event entity (state triggers miss consecutive same-type events) |
| 16 | Boot hatch | hold green ~5 s after a wake | Log shows the hatch; device stays awake for the session (OTA possible) |
| 17 | Charger detection | watch the External Power sensor while (un)plugging | Flips within ~5 s on boards where the charger answers on I2C. On the observed silent batch (no ACK even powered), power is detected only via the ≥ 4.15 V pack-voltage tie-break — with USB attached and a partially charged pack the sensor legitimately stays off and the device sleep-cycles; use the keep-awake helper or `battery_saver: 'false'` for interactive sessions (see the README caveat) |
| 18 | Sleep current | multimeter in series while asleep | Low enough to be worth it (see the checklist in [battery-saver-plan.md](battery-saver-plan.md)) |
| 19 | Keep-awake helper, while awake | create `input_boolean.e1001_keep_awake` (or your `keep_awake_entity`), set it on while on battery | Device does not sleep at the deadline; turning it off lets the next deadline apply |
| 20 | Keep-awake helper, while asleep | set the helper while the device is asleep | Takes effect at the next wake (deep sleep is unreachable); that wake stays awake until it is turned off |
| 21 | HA unreachable on battery | battery saver on, router/HA down, watch the log | Device sleeps after ~2 minutes with a "no clock sync" warning instead of staying awake forever; boot hatch overrides for debugging |
| 22 | Indoor climate in the header | clear the `dashboard_status_entity` helper (or point it at a nonexistent entity), refresh | The header center shows the on-board SHT4x temperature and humidity (thermometer + water-percent icons, the temperature in the dashboard's unit) instead of a status text; setting any status text brings the text back. Before the first SHT4x read of a boot the center stays empty — no placeholders |
| 23 | Page navigation | press the two white buttons while awake | The display toggles between the dashboard and the heating page (header bar "Heizung", one row per room: name, current → target, state icon) with a fast partial refresh — middle = next, left = previous, wrap-around; green still refreshes; the HA event types (`middle`/`left`) still fire on every press, so existing automations keep working |
| 24 | Page reset | navigate to the heating page, let the device sleep (or reboot) | The next wake shows the dashboard again — the page global is RAM-only, every boot/wake starts on page 0 |
| 25 | Battery warning overrides pages | low battery with the heating page current | The battery warning screen shows regardless of the current page (the warning check runs before the page dispatch in the display lambda) |
| 26 | Heating rows render | point `climate_1_entity` at a real thermostat, enable, refresh | One row per room, evenly distributed in the content box: name left (fitted at ~30 % box width), current `%.1f°` → target `%.1f°` with the arrow-right between, state icon right-aligned (fire = `hvac_action: heating`, snowflake = cooling, power = off; an idle room shows no icon) |
| 27 | Missing hvac_action | a thermostat whose integration serves no `hvac_action` attribute | The row falls back to the mode-derived icon: mode `off` → power icon, any other mode → no icon (clean row) |
| 28 | Non-existent or disabled slot | `climate_2_entity: climate.does_not_exist` (enabled), or `climate_2_enabled: 'false'` | The row stays hidden — a nonexistent entity never receives a state, a disabled slot is skipped; the remaining rows redistribute evenly |
| 29 | All slots without data | all four slots disabled (or no `current_temperature` ever pushed) | The content box shows the centered "Keine Thermostat-Daten" placeholder |
| 30 | Demo mode thermostats | `demo_mode: 'true'` | Four canned rooms covering every row state: Wohnzimmer/Schlafzimmer heating, Bad idle (no icon), Küche off without a target (`--°`); the enabled flags are ignored in demo mode |
| 31 | Demo, thermostats blanked | `demo_mode: 'true'` + `demo_missing: 'thermostats'` | The heating page shows its empty state ("Keine Thermostat-Daten") |
| 32 | °F on the heating page | `temperature_unit: '°F'` (or a °F HA unit system) | Heating rows show the thermostat values as delivered — HA reports climate temperatures in the unit system's unit, so no conversion is applied (unlike the SHT4x header readout, which converts); the bare `°` is unit-agnostic |

Scenarios 2/3/5/6/6b/7 are pure device-side (flash + watch);
scenario 4 needs HA; scenario 1/8/9/10/11 are best eyeballed against
the reference.

## What demo mode does not cover

- Real attribute pushes (the slot-0 fallbacks exist precisely for
  their arrival timing — see the README data-flow section).
- Wind units other than kmh (demo data assumes kmh; the mph path
  is covered by scenario 4).
- The live attribute/forecast consistency over time.

## CI

`.github/workflows/ci.yml` compiles the standard **and** the demo
variant against a pinned ESPHome version and `latest` — the demo
variant compile is how scenario 2's code path stays green without
hardware.
