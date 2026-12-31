// Host-side hardware doubles. Compile through check_wake.py with exactly the
// generated almanac that went into the candidate ESP32-C3 app.
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#define RESERVE_HOST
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
struct {
  bool allocated = false;
  unsigned char frame[480][800];
  void drawPixel(int x,int y,int color) {
    assert(allocated && x>=0 && x<800 && y>=0 && y<480);
    frame[y][x]=color==BBEP_BLACK?0:255;
  }
  void fillRect(int x,int y,int w,int h,int color) {
    for(int i=0;i<w;i++) for(int j=0;j<h;j++) drawPixel(x+i,y+j,color);
  }
  bool getBuffer() { return allocated; }
  void fillScreen(int) { memset(frame,255,sizeof frame); }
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

int main(int argc,char **argv) {
  using namespace Reserve;
  if(argc==2) {
    now=uint32_t(std::stoul(argv[1]));
    synced=now-1;
    assert(failToConnect());
    fwrite(bbep.frame,1,sizeof bbep.frame,stdout);
    return 0;
  }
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
  assert(lastRow==schedule[i-1].from);
  printf("%s %s -> ", labels[schedule[i-1].name], labels[schedule[i-1].clock]);
  now+=30;
  assert(failToConnect() && draws==1);
  now+=92;
  assert(failToConnect() && draws==2 && lastRow==schedule[i].from);
  printf("%s %s\n", labels[schedule[i].name], labels[schedule[i].clock]);
  DisplayedImage::live=true;
  reserveOnline();
  assert(!offline && !lastRow && DisplayedImage::exists());
  drawingOK=false;
  assert(!failToConnect() && !bbep.allocated);
  drawingOK=true;
  assert(failToConnect() && draws==4);
  now=synced+maxAge;
  assert(failToConnect() && !offline && !lastRow);
  assert(!failToConnect());
  wakeup_reason=-1;
  synced=now;
  assert(!failToConnect());
  wakeup_reason=ESP_SLEEP_WAKEUP_TIMER;
  for(const auto &row:schedule) {
    now=synced=row.from;
    assert(failToConnect() && lastRow==now);
  }
  puts("Setup, offline transition, redraw suppression, recovery, panel failure, expiry and manual wake passed");
}
