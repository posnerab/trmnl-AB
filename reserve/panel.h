#include "art.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace Panel {
static const Glyph &glyph(const char *&s, int style) {
  unsigned code = (unsigned char)*s++;
  if (code >= 192 && *s) {
    code = ((code & 31) << 6) | (*s++ & 63);
    for (unsigned i=0; i<sizeof(rtlCodes)/sizeof(*rtlCodes); ++i)
      if (code == rtlCodes[i]) return atlas[style][95+i];
  }
  return atlas[style][code >= 32 && code <= 126 ? code-32 : '?' - 32];
}

static int width(const char *s, int style) {
  int w=0;
  while (*s) w += glyph(s,style).advance;
  return w;
}

// All text uses a baseline. Long calendar details step down before drawing.
static int text(const char *s, int x, int baseline, int room, int style=1, bool right=false, bool inverse=false) {
  while (style && width(s,style)>room) --style;
  int w=width(s,style);
#ifdef RESERVE_HOST
  assert(w<=room);
#endif
  if (right) x+=room-w;
  int edge=x+room;
  while (*s) {
    const Glyph &g=glyph(s,style);
    if (x+g.advance>edge) break;
    for(int j=0;j<g.h;++j) for(int i=0;i<g.w;++i)
      if(pixels1bit[g.pos+j*((g.w+7)/8)+i/8] & (128>>(i%8)))
        bbep.drawPixel(x+g.x+i,baseline+g.y+j,inverse?BBEP_WHITE:BBEP_BLACK);
    x+=g.advance;
  }
  return x;
}

static unsigned angle(uint32_t now) {
  const uint32_t elapsed=now-schedule[0].from;
  const unsigned i=elapsed/21600;
  const unsigned delta=(phases[i+1]+36000-phases[i])%36000;
  return (phases[i]+delta*(elapsed%21600)/21600)%36000;
}

static void moon(unsigned phase) {
  static const char *const names[]={"New Moon","Waxing Crescent","First Quarter","Waxing Gibbous",
                                    "Full Moon","Waning Gibbous","Last Quarter","Waning Crescent"};
  const float cosine=cosf(phase*0.000174532925f);
  for(int y=-26;y<=26;++y) for(int x=-26;x<=26;++x) {
    const int d=x*x+y*y;
    if(d<=676 && (d>=600 || (phase<18000?x:-x)<cosine*sqrtf(676-y*y)))
      bbep.drawPixel(576+x,398+y,BBEP_BLACK);
  }
  char percent[28];
  snprintf(percent,sizeof percent,"%d%% illuminated",int(50*(1-cosine)+0.5f));
  text(names[((phase+2250)/4500)%8],615,395,165,2);
  text(percent,615,419,165,0);
}

// The largest two atlas sizes contain digits and the colon only.
static int fit(const char *s,int room,int style) {
  while (style && width(s,style)>room) --style;
  return style;
}

static void center(const char *s,int x,int y,int room,int style,bool inverse=false) {
  style=fit(s,room,style);
  int pad=(room-width(s,style))/2;
  text(s,x+pad,y,room-pad,style,false,inverse);
}

static void candles(int x,int y,bool inverse=false) {
  const int ink=inverse?BBEP_WHITE:BBEP_BLACK;
  for(int i=0;i<2;++i,x+=16) {
    for(int j=0;j<10;++j) {
      int r=j<7?j/2:10-j;
      bbep.fillRect(x-r,y+j,2*r+1,1,ink);
    }
    bbep.fillRect(x-3,y+12,7,10,ink);
    bbep.fillRect(x-5,y+22,11,2,ink);
    bbep.fillRect(x-1,y+24,3,5,ink);
    bbep.fillRect(x-6,y+29,13,3,ink);
  }
}

static void clockFace(const char *value,int x,int y,int room,bool wide,bool inverse) {
  char clock[16];
  snprintf(clock,sizeof clock,"%s",value);
  char *suffix=strchr(clock,' ');
  if(suffix) *suffix++=0;
  const int suffixRoom=suffix?width(suffix,3)+9:0;
  const int style=fit(clock,room-suffixRoom,wide?7:6);
  x+=(room-width(clock,style)-suffixRoom)/2;
  int end=text(clock,x,y,room-suffixRoom,style,false,inverse);
  if(suffix) text(suffix,end+9,y,suffixRoom-9,3,false,inverse);
}

static bool fridayLayout(const Row &r) {
  return !strncmp(labels[r.date],"Fri,",4) && strcmp(labels[r.period],"EVENING");
}

static void upcoming(const Row &r,bool strip) {
  unsigned rows[5], n=0;
  for(unsigned i=0;i<r.count && i<5;++i)
    if(!strip || strcmp(labels[r.ahead[i*2]],"Candle Lighting")) rows[n++]=i*2;
  const char *heading=r.tomorrow?"TOMORROW":strip?"STILL AHEAD":"NEXT UP";
  if(strip) {
    bbep.fillRect(20,312,760,2,BBEP_BLACK);
    text(heading,20,342,132,0);
    // A late Friday can already have a full tomorrow-morning preview.
    const int slots=n>3?3:n;
    const int space=(r.count>5?r.count-5:0)+n-slots;
    const int step=(622-(space?45:0))/(slots?slots:1);
    for(int i=0;i<slots;++i) {
      char item[80];
      snprintf(item,sizeof item,"%s  %s",labels[r.ahead[rows[i]]],labels[r.ahead[rows[i]+1]]);
      text(item,158+i*step,342,step-4,2,true);
    }
    if(space) {
      char more[16];
      snprintf(more,sizeof more,"+%d",space);
      text(more,735,342,45,1,true);
    }
    if(!n) text("Last zman in this period",180,342,600,1,true);
    return;
  }
  bbep.fillRect(400,61,2,183,BBEP_BLACK);
  text(heading,426,85,225,2);
  if(!n) text("Last zman in this period",426,153,354,2);
  for(unsigned i=0;i<n;++i) {
    const int base=94+(i+1)*144/n;
    const char *time=labels[r.ahead[rows[i]+1]];
    int style=n>4?2:3;
    int split=780-width(time,style);
    text(labels[r.ahead[rows[i]]],426,base,split-438,style);
    text(time,split,base,780-split,style);
  }
  if(r.count>5) {
    char more[20];
    snprintf(more,sizeof more,"+ %u later",unsigned(r.count-5));
    text(more,660,85,120,0,true);
  }
}

static void week(const Row &r,bool friday) {
  const int top=friday?230:254;
  bbep.fillRect(20,top,760,2,BBEP_BLACK);
  const char *note=labels[r.special];
  if(!strncmp(note,"Shabbos Mevarchim ",18)) note+=8;
  const char *time=labels[r.candles];
  const bool timed=!friday && *time;
  int edge=780;
  const int mid=(top+(friday?312:357))/2;
  const int line=mid+(r.today?-12:0);
  if(timed) {
    const int style=*note?3:4;
    edge-=width(time,style);
    text(time,edge,line+10,780-edge,style);
    candles(edge-36,line-17);
    edge-=58;
  }
  const char *en=labels[r.parasha], *he=labels[r.reading];
  const int available=edge-20;
  int readingRoom=available;
  if(*note || r.today) {
    const int desired=width(note,2)>width(labels[r.today],1)?width(note,2):width(labels[r.today],1);
    readingRoom=available-desired-20;
    if(readingRoom<available/2) readingRoom=available/2;
  }
  int style=5;
  while(style && width(en,style)+width(he,style==5?4:style)+14>readingRoom) --style;
  int base=mid+(style==5?18:style==4?12:8);
  int end=text(en,20,base,readingRoom,style);
  if(*he) text(he,end+14,base,20+readingRoom-end-14,style==5?4:style);
  const int left=end+width(he,style==5?4:style)+28;
  if(*note) text(note,left,line+7,edge-left,2,true);
  if(r.today) text(labels[r.today],left,mid+25,780-left,1,true);
}

static void draw(const Row &r,unsigned phase) {
  const bool friday=fridayLayout(r);
  const bool next=friday && !strcmp(labels[r.name],"Candle Lighting");
  const char *period=friday?"EREV SHABBOS":labels[r.period];
  const int tag=width(period,0)+20;
  bbep.fillRect(20,13,tag,26,BBEP_BLACK);
  text(period,30,31,tag-20,0,false,true);
  text(labels[r.date],tag+32,32,410-tag,2);
  int hebrew=width(labels[r.hdate],2);
  text(labels[r.hebrew],455,32,310-hebrew,1,true);
  text(labels[r.hdate],780-hebrew,32,hebrew,2);
  bbep.fillRect(20,49,760,2,BBEP_BLACK);

  if(next) {
    bbep.fillRect(20,60,760,161,BBEP_BLACK);
    candles(181,89,true);
    center("Candle Lighting",20,168,340,4,true);
    clockFace(labels[r.clock],353,184,427,true,true);
  } else {
    const int dy=friday?0:12;
    center(labels[r.name],20,97+dy,370,4);
    clockFace(labels[r.clock],20,180+dy,370,false,false);
    center(r.tomorrow==1?"NEXT ZMAN  /  TOMORROW":"NEXT ZMAN",20,211+dy,370,2);
    if(friday) {
      bool passed=!strcmp(labels[r.period],"EREV SHABBOS");
      for(int i=0;i<r.count && i<5;++i)
        if(!strcmp(labels[r.ahead[i*2]],"Candle Lighting")) passed=false;
      if(!passed) bbep.fillRect(405,60,375,161,BBEP_BLACK);
      else bbep.fillRect(400,60,2,161,BBEP_BLACK);
      candles(452,69,!passed);
      center("Candle Lighting",480,97,270,4,!passed);
      clockFace(labels[r.candles],405,180,375,false,!passed);
      center(passed?"EARLIER TODAY":"TODAY",405,211,375,2,!passed);
    }
  }
  upcoming(r,friday);
  week(r,friday);
  bbep.fillRect(20,357,760,2,BBEP_BLACK);
  text(r.cbj?"CBJ TODAY":"CALENDAR",21,381,500,0);
  text(labels[r.detail],21,406,492,2);
  text(labels[r.extra],21,428,492,0);
  bbep.fillRect(526,372,1,55,BBEP_BLACK);
  moon(phase);
  bbep.fillRect(0,444,800,36,BBEP_BLACK);
  text("Zmanim  /  Milwaukee",20,468,225,1,false,true);
  text(r.cbj && r.holiday?labels[r.holiday]:"Hebcal",250,468,530,1,true,true);
}
}
