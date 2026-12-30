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

static void line(const char *s, int y, bool large = false) {
  BB_RECT box;
  bbep.setFont(large ? Roboto_Black_24 : Inter_18);
  bbep.getStringBox(s, &box);
  if (box.w > bbep.width() - 40) {
    bbep.setFont(nicoclean_8);
    bbep.getStringBox(s, &box);
  }
  bbep.setCursor((bbep.width() - box.w) / 2, y);
  bbep.print(s);
}

void reserveFallback() {
  if (wakeup_reason != ESP_SLEEP_WAKEUP_TIMER) {
    reserveOnline(); // a manual wake has covered the last frame
    return;
  }
  // Match ensureDeviceSetUp(). The misleading DEVICE_REGISTERED_KEY
  // actually tracks the empty playlist graphic and is false in normal use.
  if (!preferences.isKey(PREFERENCES_API_KEY) || !preferences.isKey(PREFERENCES_FRIENDLY_ID) ||
      preferences.getBool(PREFERENCES_DEVICE_REGISTERED_KEY, false)) return;
  const auto choice = Reserve::selectRow(systemClock().getTime(), preferences.getUInt("last_sync", 0));
  const Row *row = choice.row;
  if (!row && !offline) return; // retain stock error handling
  if (!row || !offline || lastRow != row->from || DisplayedImage::exists()) {
    DisplayedImage::cover();
    need_to_refresh_display = 1;
    display_prepare_message();
    if (!bbep.getBuffer()) return;
    bbep.fillScreen(BBEP_WHITE);
    bbep.setTextColor(BBEP_BLACK, BBEP_WHITE);
    line("MILWAUKEE    /    OFFLINE", 54);
    if (row) {
      line(labels[row->date], 110);
      line(labels[row->hebrew], 155);
      line(labels[row->day], 220);
      line(labels[row->name], 279, true);
      line(labels[row->clock], 339, true);
      if (row->following) line(labels[row->following], 415);
    } else {
      line("Schedule unavailable", 233, true);
      line("Reconnect to refresh the clock and calendar", 310);
    }
    const bool drawn = display_update_epaper(REFRESH_FULL, true, true, PLANE_0);
    bbep.freeBuffer();
    if (!drawn) { lastRow = 0; return; }
    offline = row != nullptr;
    lastRow = row ? row->from : 0;
  }
  refreshInterval.applyServerRate(row ? choice.sleep : 900);
  display_sleep();
  goToSleep();
}
