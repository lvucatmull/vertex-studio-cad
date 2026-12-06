#pragma once
#include "math.hpp"
#include <array>
#include <string>
#include <vector>
namespace studio {
struct Key {
  int frame;
  float value;
  std::string mode = "linear";
  float inSlope = 0, outSlope = 0;
};
struct Channel {
  bool authored = false;
  float value = 0;
  std::vector<Key> keys;
};
struct Joint {
  std::string name;
  int parent = -1;
  Matrix bind = identity();
  std::array<Channel, 9> channels;
  struct LocalRule {
    bool locked=false, minEnabled=false, maxEnabled=false;
    float lockValue=0, minimum=-180, maximum=180;
  };
  std::array<LocalRule,6> localRules{};
  bool custom_inverse_bind=false;
  Matrix inverse_bind=identity();
};
inline float evaluate(const Channel &ch, float frame) {
  const auto &k = ch.keys;
  if (k.empty())
    return ch.value;
  if (frame <= k.front().frame)
    return k.front().value;
  for (size_t i = 1; i < k.size(); i++)
    if (frame <= k[i].frame) {
      if (frame == k[i].frame)
        return k[i].value;
      float t = (frame - k[i - 1].frame) / (k[i].frame - k[i - 1].frame);
      if (k[i - 1].mode == "cubic") {
        float dt = float(k[i].frame-k[i-1].frame), t2=t*t, t3=t2*t;
        return (2*t3-3*t2+1)*k[i-1].value + (t3-2*t2+t)*dt*k[i-1].outSlope
             + (-2*t3+3*t2)*k[i].value + (t3-t2)*dt*k[i].inSlope;
      }
      if (k[i - 1].mode == "step")
        t = 0;
      else if (k[i - 1].mode == "smooth")
        t = t * t * (3 - 2 * t);
      return k[i - 1].value + (k[i].value - k[i - 1].value) * t;
    }
  return k.back().value;
}
} // namespace studio
