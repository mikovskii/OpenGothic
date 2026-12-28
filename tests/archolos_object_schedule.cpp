#include "world/objectschedule.h"

#include <cstdio>
#include <cstdlib>

static void check(const std::string& got, const char* expected, const char* what) {
  if(got==expected)
    return;
  std::fprintf(stderr,"FAILED: %s: '%s' instead of '%s'\n",what,got.c_str(),expected);
  std::exit(1);
  }

int main() {
  ObjectSchedule s;
  auto at = [&s](int64_t day, int h, int m) {
    std::string out;
    s.tick(gtime(day,h,m),[&](std::string_view object, int32_t state){
      out += std::string(object)+(state!=0 ? "+" : "-");
      });
    return out;
    };

  // the lamps of SQ417, added while the clock is running
  check(at(3,19,0),"","empty schedule");
  s.add(gtime(0,0), "A",1);
  s.add(gtime(20,0),"A",1);
  s.add(gtime(5,0), "A",0);
  s.add(gtime(5,0), "B",0);
  check(at(3,19,59),"",   "passed entries wait for the next day");
  check(at(3,20,0), "A+", "evening");
  check(at(3,20,1), "",   "only once");
  check(at(4,0,0),  "A+", "midnight");
  check(at(4,7,0),  "A-B-","morning, after a jump");

  // INIT_* adds the same entries again
  s.add(gtime(5,0),"A",0);
  check(at(5,6,0),"A+A-B-","new day starts from the beginning, no duplicates");

  s.restart();
  check(at(5,21,0),"A+A-B-A+","after a load everything up to now");
  check(at(5,4,0),"A+","clock moved back");

  std::printf("Object schedule tests passed\n");
  return 0;
  }
