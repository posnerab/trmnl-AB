// OG only. Use the stock one-bit status renderer and invalidate its image
// marker so the live screen is redrawn even when its filename is unchanged.
#include <Arduino.h>
#include <display_internal.h>
#include <displayed_image.h>
#include <fonts.h>
#include <globals.h>
#include <misc/clock.h>
#include <sleep_session.h>
#include "reserve_select.h"

static RTC_DATA_ATTR uint32_t lastRow = 0;
static RTC_DATA_ATTR bool offline = false;

void reserveOnline() {
  offline = false;
  lastRow = 0;
}

#include "panel.h"
static RTC_DATA_ATTR unsigned lastPhase;

void reserveFallback() {
  if (wakeup_reason != ESP_SLEEP_WAKEUP_TIMER) {
    reserveOnline(); // a manual wake has covered the last frame
    return;
  }
  // Match ensureDeviceSetUp(). The misleading DEVICE_REGISTERED_KEY
  // actually tracks the empty playlist graphic and is false in normal use.
  if (!preferences.isKey(PREFERENCES_API_KEY) || !preferences.isKey(PREFERENCES_FRIENDLY_ID) ||
      preferences.getBool(PREFERENCES_DEVICE_REGISTERED_KEY, false)) return;
  const uint32_t now = systemClock().getTime();
  const auto choice = Reserve::selectRow(now, preferences.getUInt("last_sync", 0));
  const Row *row = choice.row;
  if (!row && !offline) return; // retain stock error handling
  const unsigned phase = row ? Panel::angle(now) : 0;
  if (!row || !offline || lastPhase/100 != phase/100 || lastRow != row->from || DisplayedImage::exists()) {
    DisplayedImage::cover();
    need_to_refresh_display = 1;
    display_prepare_message();
    if (!bbep.getBuffer()) return;
    bbep.fillScreen(BBEP_WHITE);
    if (row) Panel::draw(*row,phase);
    else {
      Panel::text("Schedule unavailable",32,233,730,3);
      Panel::text("Reconnect to refresh the clock and calendar",32,275,730);
    }
    const bool drawn = display_update_epaper(REFRESH_FULL, true, true, PLANE_0);
    bbep.freeBuffer();
    if (!drawn) { lastRow = 0; return; }
    lastPhase = phase;
    offline = row != nullptr;
    lastRow = row ? row->from : 0;
  }
  refreshInterval.applyServerRate(row ? choice.sleep : 900);
  display_sleep();
  goToSleep();
}
