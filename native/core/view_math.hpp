#pragma once
constexpr float kPi = 3.14159265358979323846F;

struct Vec3 {
  float x{};
  float y{};
  float z{};
};

struct RigPoint {
  std::string name;
  Vec3 position;
  int parent{-1};
};

struct Mat4 {
  std::array<float, 16> value{};
};

inline Mat4 identity() {
  Mat4 result{};
  result.value = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
  return result;
}

inline Mat4 multiply(const Mat4 &a, const Mat4 &b) {
  Mat4 result{};
  for (int column = 0; column < 4; ++column) {
    for (int row = 0; row < 4; ++row) {
      for (int index = 0; index < 4; ++index) {
        result.value[column * 4 + row] += a.value[index * 4 + row] * b.value[column * 4 + index];
      }
    }
  }
  return result;
}

inline Vec3 normalize(Vec3 value) {
  const float length = std::sqrt(value.x * value.x + value.y * value.y + value.z * value.z);
  if (length < 1e-6F)
    return {0, 1, 0};
  return {value.x / length, value.y / length, value.z / length};
}

inline Vec3 cross(Vec3 a, Vec3 b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline float dot(Vec3 a, Vec3 b) {
  return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline Mat4 perspective(float vertical_fov, float aspect, float near_plane, float far_plane) {
  const float scale = 1.0F / std::tan(vertical_fov * 0.5F);
  Mat4 result{};
  result.value[0] = scale / aspect;
  result.value[5] = scale;
  result.value[10] = (far_plane + near_plane) / (near_plane - far_plane);
  result.value[11] = -1.0F;
  result.value[14] = (2.0F * far_plane * near_plane) / (near_plane - far_plane);
  return result;
}

inline Mat4 look_at(Vec3 eye, Vec3 target, Vec3 up) {
  const Vec3 forward = normalize({target.x - eye.x, target.y - eye.y, target.z - eye.z});
  const Vec3 side = normalize(cross(forward, up));
  const Vec3 corrected_up = cross(side, forward);
  Mat4 result = identity();
  result.value[0] = side.x;
  result.value[4] = side.y;
  result.value[8] = side.z;
  result.value[1] = corrected_up.x;
  result.value[5] = corrected_up.y;
  result.value[9] = corrected_up.z;
  result.value[2] = -forward.x;
  result.value[6] = -forward.y;
  result.value[10] = -forward.z;
  result.value[12] = -dot(side, eye);
  result.value[13] = -dot(corrected_up, eye);
  result.value[14] = dot(forward, eye);
  return result;
}

inline Mat4 rotate_y(float angle) {
  Mat4 result = identity();
  result.value[0] = std::cos(angle);
  result.value[2] = -std::sin(angle);
  result.value[8] = std::sin(angle);
  result.value[10] = std::cos(angle);
  return result;
}

inline Vec3 transform_position(const float matrix[16], const float source[3]) {
  return {
      matrix[0] * source[0] + matrix[4] * source[1] + matrix[8] * source[2] + matrix[12],
      matrix[1] * source[0] + matrix[5] * source[1] + matrix[9] * source[2] + matrix[13],
      matrix[2] * source[0] + matrix[6] * source[1] + matrix[10] * source[2] + matrix[14],
  };
}

inline Vec3 transform_normal(const float matrix[16], const float source[3]) {
  return normalize({
      matrix[0] * source[0] + matrix[4] * source[1] + matrix[8] * source[2],
      matrix[1] * source[0] + matrix[5] * source[1] + matrix[9] * source[2],
      matrix[2] * source[0] + matrix[6] * source[1] + matrix[10] * source[2],
  });
}
