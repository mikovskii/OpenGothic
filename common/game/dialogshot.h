#pragma once

#include <algorithm>
#include <iterator>

// Side view of a talk. Angles are degrees between the view and the line from the listener to the speaker:
// 45 looks over the shoulder of the listener, 90 is a profile of both.
struct DialogShot {
  float angle = 0;
  float range = 0;

  // `side` is the preferred side of the line (1 or -1), `prev` is the current angle or 0.
  // `freeRange(angle)` returns a distance to the obstacle, limited by `range`.
  template<class F>
  static DialogShot pick(float range, float side, float prev, F freeRange) {
    static const float angles[] = {45,60,75,90, -45,-60,-75,-90, 30,-30, 105,-105};
    // a small move of the talkers is not a reason for a cut
    if(prev!=0) {
      const float r = freeRange(prev);
      if(r>=range*0.7f)
        return {prev,r};
      }

    DialogShot best;
    for(size_t i=0; i<std::size(angles); ++i) {
      const float a = angles[i]*side;
      const float r = std::min(freeRange(a),range);
      if(r>=range*0.9f)
        return {a,r};
      // a little more space is not worth of a worse angle
      if(i==0 || r>best.range+10.f)
        best = {a,r};
      }
    return best;
    }
  };
