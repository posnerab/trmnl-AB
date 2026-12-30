// Host-side hardware doubles. Compile through check_wake.py with exactly the
// generated almanac that went into the candidate ESP32-C3 app.
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#define RTC_DATA_ATTR
enum { ESP_SLEEP_WAKEUP_TIMER, PREFERENCES_API_KEY, PREFERENCES_FRIENDLY_ID,
       PREFERENCES_DEVICE_REGISTERED_KEY, BBEP_BLACK, BBEP_WHITE, Inter_18,
       Roboto_Black_24, nicoclean_8, REFRESH_FULL, PLANE_0 };
int wakeup_reason = ESP_SLEEP_WAKEUP_TIMER, need_to_refresh_display = 0;
uint32_t now, synced;
bool configured = true, emptyPlaylist = false;
struct Clock { uint32_t getTime() const { return now; } };
Clock systemClock() { return {}; }
struct {
  bool isKey(int k) { assert(k == PREFERENCES_API_KEY || k == PREFERENCES_FRIENDLY_ID); return configured; }
  bool getBool(int k, bool) { assert(k == PREFERENCES_DEVICE_REGISTERED_KEY); return emptyPlaylist; }
  uint32_t getUInt(const char *k, int) { assert(!strcmp(k,"last_sync")); return synced; }
} preferences;
namespace DisplayedImage {
  bool live = true;
  void cover() { live = false; }
  bool exists() { return live; }
}
struct BB_RECT { int w; };
struct {
  bool allocated = false;
  std::vector<std::string> text;
  void setFont(int) {}
  void getStringBox(const char *s, BB_RECT *rect) { rect->w = (int)strlen(s)*15; }
  int width() { return 800; }
  void setCursor(int x, int y) { assert(x >= 0 && y > 0 && y < 480); }
  void print(const char *s) { assert(allocated); text.emplace_back(s); }
  bool getBuffer() { return allocated; }
  void fillScreen(int) { text.clear(); }
  void setTextColor(int,int) {}
  void freeBuffer() { assert(allocated); allocated = false; }
} bbep;
struct {
  uint32_t seconds = 0;
  void applyServerRate(uint32_t delay) { seconds=delay; }
} refreshInterval;
int draws = 0;
bool drawingOK = true;
void display_prepare_message() { assert(!bbep.allocated); bbep.allocated = true; }
bool display_update_epaper(int, bool, bool, int) { draws++; return drawingOK; }
void display_sleep() { assert(!bbep.allocated); }
struct Sleep {};
void goToSleep() { throw Sleep{}; }

#include "reserve.cpp"

static bool failToConnect() {
  try { reserveFallback(); }
  catch (Sleep &) { return true; }
  return false;
}

int main() {
  using namespace Reserve;
  unsigned i=1;
  while(i+1<count && (schedule[i].from-schedule[i-1].from<300 ||
                     schedule[i].name==schedule[i-1].name)) ++i;
  assert(i+1<count);
  now = schedule[i].from-120;
  assert(!failToConnect()); // no time sync
  synced = now-60;
  configured = false;
  assert(!failToConnect());
  configured = true;
  emptyPlaylist = true;
  assert(!failToConnect());
  emptyPlaylist = false;
  assert(failToConnect() && draws==1 && refreshInterval.seconds==122);
  assert(!DisplayedImage::exists() && need_to_refresh_display==1);
  assert(bbep.text.at(4)==labels[schedule[i-1].name]);
  printf("%s %s -> ", bbep.text.at(4).c_str(), bbep.text.at(5).c_str());
  now+=30;
  assert(failToConnect() && draws==1);
  now+=92;
  assert(failToConnect() && draws==2 && bbep.text.at(4)==labels[schedule[i].name]);
  printf("%s %s\n", bbep.text.at(4).c_str(), bbep.text.at(5).c_str());
  DisplayedImage::live=true;
  reserveOnline();
  assert(!offline && !lastRow && DisplayedImage::exists());
  drawingOK=false;
  assert(!failToConnect() && !bbep.allocated);
  drawingOK=true;
  assert(failToConnect() && draws==4);
  now=synced+maxAge;
  assert(failToConnect() && bbep.text.at(1)=="Schedule unavailable");
  assert(!failToConnect());
  wakeup_reason=-1;
  synced=now;
  assert(!failToConnect());
  puts("Setup, offline transition, redraw suppression, recovery, panel failure, expiry and manual wake passed");
}
