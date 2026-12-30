// Build against the generated almanac used for the exact OG image.
#include "reserve_select.h"
#include <cassert>
#include <cstdio>
#include <cstring>
int main() {
  using namespace Reserve;
  assert(count && !selectRow(0,0).row);
  const auto start = schedule[0].from;
  assert(!selectRow(start,0).row);
  assert(!selectRow(start,start+1).row);
  assert(!selectRow(start+maxAge,start).row);
  assert(!selectRow(expires,expires-20).row);
  for(unsigned i=0; i<count; ++i) {
    const auto &row = schedule[i];
    const auto until = i+1<count ? schedule[i+1].from : expires;
    assert(row.from < until);
    assert(row.name && row.clock && row.date);
    assert(strlen(labels[row.clock]) >= 7);
    for(auto t=row.from;t<until;t+=60) {
      const auto result=selectRow(t,t-1);
      assert(result.row==&row);
      assert(result.sleep>=60 && result.sleep<=900);
      assert(result.sleep<=until-t+60);
    }
    assert(selectRow(until-1,until-60).row==&row);
  }
  printf("Passed all %u intervals, clock guards and expiry\n",count);
}
