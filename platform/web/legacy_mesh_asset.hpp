#pragma once
class MeshAsset final : public cad::morph::GeometryAdapter {
public:
  void initialize(const wgpu::Device &device, const wgpu::Queue &queue) {
    device_ = device;
    queue_ = queue;
  }

  bool load(const char *file_path) {
    cgltf_options options{};
    cgltf_data *data = nullptr;
    if (cgltf_parse_file(&options, file_path, &data) != cgltf_result_success) {
      error_ = "Unable to parse GLB";
      return false;
    }
    if (cgltf_load_buffers(&options, data, file_path) != cgltf_result_success) {
      cgltf_free(data);
      error_ = "Unable to load GLB buffers";
      return false;
    }

    positions_.clear();
    vertex_joint_nodes_.clear();
    vertex_weights_.clear();
    bind_joints_.clear();
    normals_.clear();
    indices_.clear();
    rig_points_.clear();
    rig_marker_positions_.clear();
    rig_line_positions_.clear();
    skin_count_ = data->skins_count;
    weighted_vertex_count_ = 0;
    minimum_ = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
                std::numeric_limits<float>::max()};
    maximum_ = {-minimum_.x, -minimum_.y, -minimum_.z};

    for (cgltf_size node_index = 0; node_index < data->nodes_count; ++node_index) {
      const cgltf_node &node = data->nodes[node_index];
      if (node.mesh == nullptr)
        continue;
      float world[16]{};
      cgltf_node_transform_world(&node, world);
      for (cgltf_size primitive_index = 0; primitive_index < node.mesh->primitives_count;
           ++primitive_index) {
        const cgltf_primitive &primitive = node.mesh->primitives[primitive_index];
        const cgltf_accessor *position_accessor = nullptr;
        const cgltf_accessor *normal_accessor = nullptr;
        const cgltf_accessor *joint_accessor = nullptr;
        const cgltf_accessor *weight_accessor = nullptr;
        for (cgltf_size attribute_index = 0; attribute_index < primitive.attributes_count;
             ++attribute_index) {
          const cgltf_attribute &attribute = primitive.attributes[attribute_index];
          if (attribute.type == cgltf_attribute_type_position)
            position_accessor = attribute.data;
          if (attribute.type == cgltf_attribute_type_normal)
            normal_accessor = attribute.data;
          if (attribute.type == cgltf_attribute_type_joints)
            joint_accessor = attribute.data;
          if (attribute.type == cgltf_attribute_type_weights)
            weight_accessor = attribute.data;
        }
        if (position_accessor == nullptr)
          continue;
        if (joint_accessor != nullptr && weight_accessor != nullptr &&
            joint_accessor->count == position_accessor->count &&
            weight_accessor->count == position_accessor->count) {
          weighted_vertex_count_ += position_accessor->count;
        }

        const std::uint32_t base_vertex = static_cast<std::uint32_t>(positions_.size() / 3);
        for (cgltf_size vertex_index = 0; vertex_index < position_accessor->count; ++vertex_index) {
          float source_position[3]{};
          float source_normal[3]{0, 1, 0};
          cgltf_accessor_read_float(position_accessor, vertex_index, source_position, 3);
          if (normal_accessor != nullptr)
            cgltf_accessor_read_float(normal_accessor, vertex_index, source_normal, 3);
          const Vec3 position = transform_position(world, source_position);
          const Vec3 normal = transform_normal(world, source_normal);
          positions_.insert(positions_.end(), {position.x, position.y, position.z});
          std::array<int, 4> owners{-1, -1, -1, -1};
          std::array<float, 4> weights{0, 0, 0, 0};
          if (joint_accessor && weight_accessor && node.skin) {
            cgltf_uint ids[4]{};
            cgltf_accessor_read_uint(joint_accessor, vertex_index, ids, 4);
            cgltf_accessor_read_float(weight_accessor, vertex_index, weights.data(), 4);
            for (int k = 0; k < 4; k++)
              if (ids[k] < node.skin->joints_count)
                owners[k] = int(node.skin->joints[ids[k]] - data->nodes);
          }
          vertex_joint_nodes_.push_back(owners);
          vertex_weights_.push_back(weights);
          normals_.insert(normals_.end(), {normal.x, normal.y, normal.z});
          minimum_.x = std::min(minimum_.x, position.x);
          minimum_.y = std::min(minimum_.y, position.y);
          minimum_.z = std::min(minimum_.z, position.z);
          maximum_.x = std::max(maximum_.x, position.x);
          maximum_.y = std::max(maximum_.y, position.y);
          maximum_.z = std::max(maximum_.z, position.z);
        }
        if (primitive.indices != nullptr) {
          for (cgltf_size index = 0; index < primitive.indices->count; ++index) {
            indices_.push_back(base_vertex + static_cast<std::uint32_t>(cgltf_accessor_read_index(
                                                 primitive.indices, index)));
          }
        } else {
          for (cgltf_size index = 0; index < position_accessor->count; ++index) {
            indices_.push_back(base_vertex + static_cast<std::uint32_t>(index));
          }
        }
      }
    }

    std::vector<const cgltf_node *> joint_nodes;
    for (cgltf_size node_index = 0; node_index < data->nodes_count; ++node_index) {
      const cgltf_node *candidate = &data->nodes[node_index];
      bool used_by_skin = false;
      for (cgltf_size skin_index = 0; skin_index < data->skins_count && !used_by_skin;
           ++skin_index) {
        const cgltf_skin &skin = data->skins[skin_index];
        for (cgltf_size joint_index = 0; joint_index < skin.joints_count; ++joint_index) {
          if (skin.joints[joint_index] == candidate) {
            used_by_skin = true;
            break;
          }
        }
      }
      if (used_by_skin)
        joint_nodes.push_back(candidate);
    }
    for (const cgltf_node *joint : joint_nodes) {
      float world[16]{};
      cgltf_node_transform_world(joint, world);
      int parent_index = -1;
      const cgltf_node *parent = joint->parent;
      while (parent != nullptr && parent_index < 0) {
        const auto found = std::find(joint_nodes.begin(), joint_nodes.end(), parent);
        if (found != joint_nodes.end())
          parent_index = static_cast<int>(std::distance(joint_nodes.begin(), found));
        parent = parent->parent;
      }
      rig_points_.push_back({joint->name != nullptr ? joint->name : "Unnamed_JNT",
                             {world[12], world[13], world[14]},
                             parent_index});
    }
    for (const cgltf_node *joint : joint_nodes) {
      studio::Joint j;
      j.name = joint->name ? joint->name : "Joint";
      cgltf_node_transform_local(joint, j.bind.data());
      auto parent = std::find(joint_nodes.begin(), joint_nodes.end(), joint->parent);
      j.parent = parent == joint_nodes.end() ? -1 : int(parent - joint_nodes.begin());
      bind_joints_.push_back(j);
    }
    for (auto &owners : vertex_joint_nodes_)
      for (int &owner : owners) {
        if (owner < 0)
          continue;
        auto found = std::find(joint_nodes.begin(), joint_nodes.end(), data->nodes + owner);
        owner = found == joint_nodes.end() ? -1 : int(found - joint_nodes.begin());
      }
    cgltf_free(data);
    base_normals_ = normals_;

    if (positions_.empty()) {
      error_ = "GLB contains no renderable mesh";
      return false;
    }
    upload_rig();
    base_positions_ = positions_;
    blend_delta_.resize(positions_.size());
    const float height = std::max(maximum_.y - minimum_.y, 0.001F);
    for (std::size_t index = 0; index < positions_.size() / 3; ++index) {
      const float normalized_height = (positions_[index * 3 + 1] - minimum_.y) / height;
      blend_delta_[index * 3] = std::sin(normalized_height * kPi) * 0.18F;
      blend_delta_[index * 3 + 1] = 0.0F;
      blend_delta_[index * 3 + 2] = normalized_height * normalized_height * 0.12F;
    }
    upload_all();
    error_.clear();
    return true;
  }

  bool load_generated(const cad::kernel::TriangleMesh &mesh) {
    if (mesh.positions.empty() || mesh.positions.size() != mesh.normals.size() ||
        mesh.indices.empty()) {
      error_ = "CAD kernel returned an invalid render mesh";
      return false;
    }
    positions_ = mesh.positions;
    normals_ = mesh.normals;
    indices_ = mesh.indices;
    base_positions_ = positions_;
    blend_delta_.assign(positions_.size(), 0.0F);
    rig_points_.clear();
    rig_marker_positions_.clear();
    rig_line_positions_.clear();
    skin_count_ = 0;
    weighted_vertex_count_ = 0;
    minimum_ = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
                std::numeric_limits<float>::max()};
    maximum_ = {-minimum_.x, -minimum_.y, -minimum_.z};
    for (std::size_t index = 0; index < positions_.size() / 3; ++index) {
      minimum_.x = std::min(minimum_.x, positions_[index * 3]);
      minimum_.y = std::min(minimum_.y, positions_[index * 3 + 1]);
      minimum_.z = std::min(minimum_.z, positions_[index * 3 + 2]);
      maximum_.x = std::max(maximum_.x, positions_[index * 3]);
      maximum_.y = std::max(maximum_.y, positions_[index * 3 + 1]);
      maximum_.z = std::max(maximum_.z, positions_[index * 3 + 2]);
    }
    upload_all();
    ++revision_;
    error_.clear();
    return true;
  }

  void set_rig_points(std::vector<RigPoint> points) {
    rig_points_ = std::move(points);
    upload_rig();
  }

  void apply_morph(int algorithm, float strength) {
    using namespace cad::morph;
    const ConstGeometryView base{base_positions_.data(), vertex_count(), 3};
    const MutableGeometryView destination{positions_.data(), vertex_count(), 3};
    if (std::abs(strength) < 0.0001F) {
      Library::reset(base, destination);
    } else if (algorithm == 0) {
      const BlendTarget target{blend_delta_.data(), strength};
      Library::blend_shapes(base, destination, std::span<const BlendTarget>(&target, 1));
    } else if (algorithm == 1) {
      const Vec3 center{
          (minimum_.x + maximum_.x) * 0.5F,
          maximum_.y - (maximum_.y - minimum_.y) * 0.22F,
          (minimum_.z + maximum_.z) * 0.5F,
      };
      const float radius = std::max(maximum_.y - minimum_.y, maximum_.z - minimum_.z) * 0.38F;
      const RbfHandle handle{
          {center.x, center.y, center.z}, {strength * 0.3F, 0, strength * 0.15F}, radius};
      Library::radial_basis(base, destination, std::span<const RbfHandle>(&handle, 1));
    } else {
      Lattice2x2x2 lattice{};
      lattice.minimum = {minimum_.x, minimum_.y, minimum_.z};
      lattice.maximum = {maximum_.x, maximum_.y, maximum_.z};
      lattice.corner_delta[4] = {-0.16F * strength, 0, 0.12F * strength};
      lattice.corner_delta[5] = {0.16F * strength, 0, 0.12F * strength};
      lattice.corner_delta[6] = {-0.16F * strength, 0, -0.12F * strength};
      lattice.corner_delta[7] = {0.16F * strength, 0, -0.12F * strength};
      Library::lattice_ffd(base, destination, lattice);
    }
    queue_.WriteBuffer(position_buffer_, 0, positions_.data(), positions_.size() * sizeof(float));
    ++revision_;
  }

  const std::vector<studio::Joint> &bind_joints() const { return bind_joints_; }
  studio::Json mesh_probe() const {
    studio::Json result = studio::Json::array();
    std::array<bool, 64> seen{};
    for (size_t i = 0; i < vertex_joint_nodes_.size(); i++) {
      int owner = vertex_joint_nodes_[i][0];
      if (owner < 0 || owner >= 64 || seen[owner])
        continue;
      seen[owner] = true;
      result.push_back(
          {{"joint", owner},
           {"position", {positions_[i * 3], positions_[i * 3 + 1], positions_[i * 3 + 2]}},
           {"rest",
            {base_positions_[i * 3], base_positions_[i * 3 + 1], base_positions_[i * 3 + 2]}}});
    }
    return result;
  }
  void apply_pose(const studio::Document &doc) {
    studio::deform_mesh(base_positions_, base_normals_, vertex_joint_nodes_, vertex_weights_,
                        doc.skin, positions_, normals_);
    for (size_t i = 0; i < rig_points_.size(); i++)
      rig_points_[i].position = {doc.world[i][12], doc.world[i][13], doc.world[i][14]};
    upload_rig();
    queue_.WriteBuffer(position_buffer_, 0, positions_.data(), positions_.size() * sizeof(float));
    queue_.WriteBuffer(normal_buffer_, 0, normals_.data(), normals_.size() * sizeof(float));
    ++revision_;
  }

  [[nodiscard]] const wgpu::Buffer &position_buffer() const { return position_buffer_; }
  [[nodiscard]] const wgpu::Buffer &normal_buffer() const { return normal_buffer_; }
  [[nodiscard]] const wgpu::Buffer &index_buffer() const { return index_buffer_; }
  [[nodiscard]] const wgpu::Buffer &rig_line_buffer() const { return rig_line_buffer_; }
  [[nodiscard]] const wgpu::Buffer &rig_point_buffer() const { return rig_point_buffer_; }
  [[nodiscard]] std::uint32_t index_count() const {
    return static_cast<std::uint32_t>(indices_.size());
  }
  [[nodiscard]] std::uint32_t rig_line_vertex_count() const {
    return static_cast<std::uint32_t>(rig_line_positions_.size() / 3);
  }
  [[nodiscard]] std::uint32_t rig_point_vertex_count() const {
    return static_cast<std::uint32_t>(rig_marker_positions_.size() / 3);
  }

  cad::morph::MutableGeometryView acquire_mutable_positions() override {
    return {positions_.data(), vertex_count(), 3};
  }

  cad::morph::ConstGeometryView base_positions() const override {
    return {base_positions_.data(), vertex_count(), 3};
  }

  bool validate_and_commit() override {
    queue_.WriteBuffer(position_buffer_, 0, positions_.data(), positions_.size() * sizeof(float));
    ++revision_;
    return true;
  }

  [[nodiscard]] std::size_t vertex_count() const { return positions_.size() / 3; }
  [[nodiscard]] std::size_t triangle_count() const { return indices_.size() / 3; }
  [[nodiscard]] std::size_t rig_point_count() const { return rig_points_.size(); }
  [[nodiscard]] std::size_t skin_count() const { return skin_count_; }
  [[nodiscard]] std::size_t weighted_vertex_count() const { return weighted_vertex_count_; }
  [[nodiscard]] const std::vector<RigPoint> &rig_points() const { return rig_points_; }
  [[nodiscard]] std::uint64_t revision() const { return revision_; }
  [[nodiscard]] Vec3 center() const {
    return {(minimum_.x + maximum_.x) * 0.5F, (minimum_.y + maximum_.y) * 0.5F,
            (minimum_.z + maximum_.z) * 0.5F};
  }
  [[nodiscard]] float radius() const {
    const Vec3 extent{maximum_.x - minimum_.x, maximum_.y - minimum_.y, maximum_.z - minimum_.z};
    return std::max({extent.x, extent.y, extent.z}) * 0.62F;
  }
  [[nodiscard]] const std::string &error() const { return error_; }

private:
  void upload_rig() {
    rig_marker_positions_.clear();
    rig_line_positions_.clear();
    const float marker_radius = std::max(radius() * 0.035F, 0.025F);
    constexpr std::array<std::array<int, 2>, 12> marker_edges{{
        {0, 2},
        {0, 3},
        {0, 4},
        {0, 5},
        {1, 2},
        {1, 3},
        {1, 4},
        {1, 5},
        {2, 4},
        {4, 3},
        {3, 5},
        {5, 2},
    }};
    for (const RigPoint &point : rig_points_) {
      const std::array<Vec3, 6> marker{{
          {point.position.x, point.position.y + marker_radius, point.position.z},
          {point.position.x, point.position.y - marker_radius, point.position.z},
          {point.position.x + marker_radius, point.position.y, point.position.z},
          {point.position.x - marker_radius, point.position.y, point.position.z},
          {point.position.x, point.position.y, point.position.z + marker_radius},
          {point.position.x, point.position.y, point.position.z - marker_radius},
      }};
      for (const auto &edge : marker_edges) {
        const Vec3 &a = marker[static_cast<std::size_t>(edge[0])];
        const Vec3 &b = marker[static_cast<std::size_t>(edge[1])];
        rig_marker_positions_.insert(rig_marker_positions_.end(), {a.x, a.y, a.z, b.x, b.y, b.z});
      }
      if (point.parent >= 0 && static_cast<std::size_t>(point.parent) < rig_points_.size()) {
        const RigPoint &parent = rig_points_[static_cast<std::size_t>(point.parent)];
        rig_line_positions_.insert(rig_line_positions_.end(), {
                                                                  parent.position.x,
                                                                  parent.position.y,
                                                                  parent.position.z,
                                                                  point.position.x,
                                                                  point.position.y,
                                                                  point.position.z,
                                                              });
      }
    }
    rig_point_buffer_ = cad::gpu::create_buffer(
        device_, queue_, "Rig point markers", wgpu::BufferUsage::Vertex,
        rig_marker_positions_.data(), rig_marker_positions_.size() * sizeof(float));
    rig_line_buffer_ = cad::gpu::create_buffer(
        device_, queue_, "Rig bone lines", wgpu::BufferUsage::Vertex, rig_line_positions_.data(),
        rig_line_positions_.size() * sizeof(float));
  }

  void upload_all() {
    position_buffer_ = cad::gpu::create_buffer(device_, queue_, "C++ vertex arena positions",
                                               wgpu::BufferUsage::Vertex, positions_.data(),
                                               positions_.size() * sizeof(float));
    normal_buffer_ = cad::gpu::create_buffer(device_, queue_, "C++ vertex arena normals",
                                             wgpu::BufferUsage::Vertex, normals_.data(),
                                             normals_.size() * sizeof(float));
    index_buffer_ = cad::gpu::create_buffer(device_, queue_, "C++ vertex arena indices",
                                            wgpu::BufferUsage::Index, indices_.data(),
                                            indices_.size() * sizeof(std::uint32_t));
  }

  std::vector<studio::Joint> bind_joints_;
  std::vector<std::array<int, 4>> vertex_joint_nodes_;
  std::vector<std::array<float, 4>> vertex_weights_;
  std::vector<float> base_normals_;
  std::vector<float> base_positions_;
  std::vector<float> positions_;
  std::vector<float> normals_;
  std::vector<float> blend_delta_;
  std::vector<std::uint32_t> indices_;
  std::vector<RigPoint> rig_points_;
  std::vector<float> rig_marker_positions_;
  std::vector<float> rig_line_positions_;
  Vec3 minimum_{};
  Vec3 maximum_{};
  wgpu::Device device_;
  wgpu::Queue queue_;
  wgpu::Buffer position_buffer_;
  wgpu::Buffer normal_buffer_;
  wgpu::Buffer index_buffer_;
  wgpu::Buffer rig_point_buffer_;
  wgpu::Buffer rig_line_buffer_;
  std::size_t skin_count_{};
  std::size_t weighted_vertex_count_{};
  std::uint64_t revision_{1};
  std::string error_;
};

struct ViewportRect {
  int x{};
  int y{};
  int width{};
  int height{};
};
