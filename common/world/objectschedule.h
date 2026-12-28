#pragma once

#include "game/gametime.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Daily schedule of single objects, see Wld_SetObjectRoutine. As in the original engine, entries
// run in order of time, and the list starts over on a new day and after a load.
class ObjectSchedule final {
  public:
    void add(gtime time, std::string_view object, int32_t state) {
      for(auto& i:entries)
        if(i.time==time && i.object==object) {
          i.state = state;
          return;
          }
      const Entry e{time,std::string(object),state};
      entries.insert(std::upper_bound(entries.begin(),entries.end(),e,[](const Entry& l, const Entry& r){
        return l.time<r.time;
        }),e);
      }

    void restart() { day = -1; }

    // run(object,state); must not change the schedule
    template<class Run>
    void tick(gtime now, const Run& run) {
      const gtime time  = now.timeInDay();
      const bool  begin = now.day()!=day || time<done;
      for(auto& i:entries)
        if((begin || done<i.time) && i.time<=time)
          run(i.object,i.state);
      day  = now.day();
      done = time;
      }

  private:
    struct Entry {
      gtime       time;
      std::string object;
      int32_t     state = 0;
      };

    std::vector<Entry> entries;
    int64_t            day = -1;
    gtime              done;
  };
