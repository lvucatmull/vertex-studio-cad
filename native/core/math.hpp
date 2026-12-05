#pragma once
#include <array>
#include <cmath>
#include <stdexcept>
namespace studio {
using Matrix = std::array<float, 16>;
inline Matrix identity() {
  return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
}
inline Matrix multiply(const Matrix &a, const Matrix &b) {
  Matrix m{};
  for (int c = 0; c < 4; c++)
    for (int r = 0; r < 4; r++)
      for (int k = 0; k < 4; k++)
        m[c * 4 + r] += a[k * 4 + r] * b[c * 4 + k];
  return m;
}
inline std::array<float, 3> point(const Matrix &m, std::array<float, 3> p, bool normal = false) {
  return {m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + (normal ? 0 : m[12]),
          m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + (normal ? 0 : m[13]),
          m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + (normal ? 0 : m[14])};
}
inline Matrix inverse(Matrix m) {
  Matrix out = identity();
  for (int i = 0; i < 4; i++) {
    int pivot = i;
    for (int r = i + 1; r < 4; r++)
      if (std::abs(m[i * 4 + r]) > std::abs(m[i * 4 + pivot]))
        pivot = r;
    if (std::abs(m[i * 4 + pivot]) < 1e-8f)
      throw std::runtime_error("Singular bind transform");
    for (int c = 0; c < 4; c++) {
      std::swap(m[c * 4 + i], m[c * 4 + pivot]);
      std::swap(out[c * 4 + i], out[c * 4 + pivot]);
    }
    float v = m[i * 4 + i];
    for (int c = 0; c < 4; c++) {
      m[c * 4 + i] /= v;
      out[c * 4 + i] /= v;
    }
    for (int r = 0; r < 4; r++)
      if (r != i) {
        float v2 = m[i * 4 + r];
        for (int c = 0; c < 4; c++) {
          m[c * 4 + r] -= v2 * m[c * 4 + i];
          out[c * 4 + r] -= v2 * out[c * 4 + i];
        }
      }
  }
  return out;
}
inline Matrix trs(const std::array<float, 9> &v) {
  Matrix t = identity(), x = identity(), y = identity(), z = identity(), s = identity();
  t[12] = v[0];
  t[13] = v[1];
  t[14] = v[2];
  float a = v[3] * 0.01745329252f, b = v[4] * 0.01745329252f, c = v[5] * 0.01745329252f;
  x[5] = x[10] = cos(a);
  x[6] = sin(a);
  x[9] = -sin(a);
  y[0] = y[10] = cos(b);
  y[2] = -sin(b);
  y[8] = sin(b);
  z[0] = z[5] = cos(c);
  z[1] = sin(c);
  z[4] = -sin(c);
  s[0] = v[6];
  s[5] = v[7];
  s[10] = v[8];
  return multiply(t, multiply(z, multiply(y, multiply(x, s))));
}
} // namespace studio
