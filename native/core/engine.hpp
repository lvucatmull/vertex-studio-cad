#pragma once
#include "rig.hpp"
#include <optional>
namespace studio {
// Scene evaluation, animation, project persistence and commands are platform independent.
// Asset loading and presentation are supplied by adapters.
class Engine {
public:
  Document document;
  int selected = 1;
  bool playing = false;
  std::array<int, 2> playback_range{1, 96};
  std::optional<float> playback_cursor;
  std::optional<Document> drag_base;
  struct TweenChannel { int joint,channel; float before,after; };
  struct TweenEdit { Document base; std::vector<TweenChannel> channels; int frame; };
  std::optional<TweenEdit> tween;
  bool can_tween(const Json &selection) const;
  void command(const Json &command);
  Json state() const;
};
} // namespace studio
