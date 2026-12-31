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

static void draw(const Row &r,unsigned phase) {
  const char *period=labels[r.period];
  int tag=width(period,0)+22;
  bbep.fillRect(20,12,tag,25,BBEP_BLACK);
  text(period,31,30,tag-20,0,false,true);
  text(labels[r.date],20,61,425,2);
  text(labels[r.hdate],465,32,315,2,true);
  text(labels[r.hebrew],465,58,315,1,true);
  bbep.fillRect(20,73,760,2,BBEP_BLACK);

  // Match the live day/night symbol without storing an SVG renderer.
  const bool night = strstr(period,"EVENING") || strstr(period,"NIGHT");
  for(int y=-12;y<=12;++y) for(int x=-12;x<=12;++x) {
    int d=x*x+y*y;
    bool ray=(x==0 || y==0 || x==y || x==-y) && d>=81 && d<=144;
    bool ink=night ? (d<=110 && (x-5)*(x-5)+(y+4)*(y+4)>84) : ((d>=20 && d<=42)||ray);
    if(ink) bbep.drawPixel(34+x,99+y,BBEP_BLACK);
  }
  text(r.tomorrow==1?"NEXT ZMAN  /  TOMORROW":"NEXT ZMAN",56,105,320,0);
  char clock[16];
  snprintf(clock,sizeof clock,"%s",labels[r.clock]);
  char *suffix=strchr(clock,' ');
  if (suffix) *suffix++=0;
  int end=text(clock,18,170,295,4);
  if (suffix) text(suffix,end+9,170,50,2);
  text(labels[r.name],21,209,365,3);
  bbep.fillRect(399,94,1,119,BBEP_BLACK);
  text(r.tomorrow?"TOMORROW":"STILL AHEAD",420,105,260,0);
  if(!r.count) text("Last zman in this period",420,139,360);
  for(int i=0;i<r.count && i<5;++i) {
    text(labels[r.ahead[2*i]],420,130+i*22,265);
    text(labels[r.ahead[2*i+1]],690,130+i*22,90,2,true);
  }
  if(r.count>5) {
    char more[20];
    snprintf(more,sizeof more,"+ %u later",unsigned(r.count-5));
    text(more,680,105,100,0,true);
  }
  bbep.fillRect(20,232,760,2,BBEP_BLACK);
  text("THIS SHABBOS",21,258,280,0);
  text(labels[r.parasha],20,292,460,3);
  text(labels[r.reading],500,292,280,3,true);
  char detail[192];
  snprintf(detail,sizeof detail,"Candle lighting %s%s%s",labels[r.candles],r.special?"  /  ":"",labels[r.special]);
  text(detail,21,320,758,2);
  text(labels[r.today],21,344,758,1);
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
