#pragma once
#include "../vendor/json.hpp"
#include "animation.hpp"
#include <map>
#include "camera.hpp"
namespace studio {
using Json = nlohmann::json;
class Document {
public:
  std::map<int, std::array<float,3>> vertex_offsets;
  Json rendering, lights;
  int vertex_count = 0; // Asset schema supplied by the loader; never serialized.
  std::vector<Joint> joints;
  std::vector<Joint> base_joints;
  bool rig_edited=false;
  std::vector<Matrix> rest_world() const;
  bool joint_command(const Json &cmd);
  Json imports=Json::array();
  Json review_markers=Json::array();
  std::vector<Matrix> review_pose(int at) const;
  int base_vertex_count=-1;
  bool import_command(const Json &cmd);
  std::vector<Matrix> world, skin;
  float frame = 1;
  int end = 96, fps = 24;
  std::string model = "industrial-robot-arm-rigged";
  std::map<std::pair<int, int>, float> draft;
  // Evaluated control result, never serialized as authored animation.
  std::map<std::pair<int, int>, float> solved;
  Json ik = Json::array(), constraints = Json::array(), layers = Json::array();
  int active_layer = -1;
  float posed(int j, int c) const;
  float restricted(int j,int c,float value) const;
  bool has_local_rules(int j) const;
  void require_unlocked(int j,int c) const;
  void evaluate_controls();
  bool control_command(const Json &cmd);
  void validate_controls() const;
  Json ik_pose(int index) const;
  std::array<float,3> constraint_offset(int index) const;
  Channel &editable(int j, int c);
  const Channel &curve(int j, int c) const;
  float layer_value_for_pose(int j,int c,float composed) const;
  std::vector<std::vector<std::array<Channel,9>>> layer_channels;
  std::string name = "Untitled shot";
  std::array<float, 3> camera{0.72f, 0.36f, 5.f};
  std::vector<ShotCamera> cameras;
  int render_camera=-1;
  bool camera_command(const Json&);
  std::vector<Json> past, future;
  void initialize(std::vector<Joint> nodes);
  void evaluate_scene();
  Json save() const;
  void load(const Json &data);
  static bool valid_mode(const std::string &m);
  static void validate_value(float v, int c);
  static void sort(Channel &c);
  void checkpoint();
  Json history_state() const;
  void command(const Json &cmd);
  void mutate(const Json &cmd);
  void upsert(Channel &c, int f, float v, std::string mode, bool replaceMode);
  Json state() const;
};
} // namespace studio
