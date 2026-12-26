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

// View of the hero at a workplace: over the right shoulder by default (45 degrees).
struct WorkShot {
  // `freeRange(angle)` returns a distance to the obstacle, limited by Open: the camera needs about 200.
  static constexpr float Open  = 250.f;
  // Less space than this turns into a view of the head from above.
  static constexpr float Tight = 180.f;

  template<class F>
  static float pick(F freeRange) {
    const float right = freeRange(45.f);
    const float left  = freeRange(-45.f);
    // shelves and hanging things around stoves and tables: left side is taken, if it is much more open
    float best  = left>right*1.3f ? -45.f : 45.f;
    float range = std::max(right,left);
    if(range>=Tight)
      return best;
    for(float a:{75.f,-75.f,105.f,-105.f,135.f,-135.f}) {
      const float r = freeRange(a);
      if(r>=Tight)
        return a;
      if(r>range+10.f) {
        best  = a;
        range = r;
        }
      }
    return best;
    }
  };
