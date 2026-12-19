#pragma once

#include <cmath>

#include "tag_ch2_path_refinement/tag_ch2_cost_model.hpp"

namespace tag_ch2
{

inline bool same_point_exact(const Point2d & a, const Point2d & b) noexcept
{
  return a.x == b.x && a.y == b.y;
}

// Per-axis planning endpoint tolerance. Never use for frozen identity.
inline bool same_point_near(const Point2d & a, const Point2d & b) noexcept
{
  constexpr double epsilon = 1.0e-6;
  return std::abs(a.x - b.x) <= epsilon && std::abs(a.y - b.y) <= epsilon;
}

struct AxisAlignedRectangle
{
  double x_min{};
  double x_max{};
  double y_min{};
  double y_max{};
};

// Computes r_b = r_r + r_s. Both inputs must be finite and non-negative.
double corridor_half_width(double robot_radius, double safety_margin);

// Returns the shortest Euclidean distance to the closed finite segment [start, end].
double distance_point_to_segment(
  const Point2d & point, const Point2d & start, const Point2d & end);

// The capsule is closed: points whose distance equals half_width are included.
bool point_in_capsule(
  const Point2d & point, const Point2d & start, const Point2d & end,
  double half_width);

// Returns the exact axis-aligned extrema of the capsule.
AxisAlignedRectangle capsule_bounding_box(
  const Point2d & start, const Point2d & end, double half_width);

// Returns true exactly when the closed capsule is a subset of rectangle.
bool capsule_fully_inside_rectangle(
  const Point2d & start, const Point2d & end, double half_width,
  const AxisAlignedRectangle & rectangle);

}  // namespace tag_ch2
