#include "tag_ch2_path_refinement/tag_ch2_geometry.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace tag_ch2
{

namespace
{
void validate_point(const Point2d & point, const char * name)
{
  if (!std::isfinite(point.x) || !std::isfinite(point.y)) {
    throw std::invalid_argument(std::string(name) + " must have finite coordinates");
  }
}

void validate_half_width(double half_width)
{
  if (!std::isfinite(half_width) || half_width < 0.0) {
    throw std::invalid_argument("capsule half-width must be finite and non-negative");
  }
}

void validate_rectangle(const AxisAlignedRectangle & rectangle)
{
  if (!std::isfinite(rectangle.x_min) || !std::isfinite(rectangle.x_max) ||
    !std::isfinite(rectangle.y_min) || !std::isfinite(rectangle.y_max))
  {
    throw std::invalid_argument("rectangle bounds must be finite");
  }
  if (rectangle.x_min > rectangle.x_max || rectangle.y_min > rectangle.y_max) {
    throw std::invalid_argument("rectangle minimum bounds must not exceed maximum bounds");
  }
}
}  // namespace

double corridor_half_width(double robot_radius, double safety_margin)
{
  if (!std::isfinite(robot_radius) || !std::isfinite(safety_margin) ||
    robot_radius < 0.0 || safety_margin < 0.0)
  {
    throw std::invalid_argument("robot radius and safety margin must be finite and non-negative");
  }
  const double half_width = robot_radius + safety_margin;
  if (!std::isfinite(half_width)) {
    throw std::invalid_argument("robot radius plus safety margin is not finite");
  }
  return half_width;
}

double distance_point_to_segment(
  const Point2d & point, const Point2d & start, const Point2d & end)
{
  validate_point(point, "point");
  validate_point(start, "segment start");
  validate_point(end, "segment end");

  const long double dx = static_cast<long double>(end.x) - start.x;
  const long double dy = static_cast<long double>(end.y) - start.y;
  const long double px = static_cast<long double>(point.x) - start.x;
  const long double py = static_cast<long double>(point.y) - start.y;
  const long double squared_length = dx * dx + dy * dy;

  if (squared_length == 0.0L) {
    return static_cast<double>(std::hypot(px, py));
  }

  long double lambda = (px * dx + py * dy) / squared_length;
  lambda = std::max(0.0L, std::min(1.0L, lambda));
  const long double nearest_x = static_cast<long double>(start.x) + lambda * dx;
  const long double nearest_y = static_cast<long double>(start.y) + lambda * dy;
  return static_cast<double>(std::hypot(
    static_cast<long double>(point.x) - nearest_x,
    static_cast<long double>(point.y) - nearest_y));
}

bool point_in_capsule(
  const Point2d & point, const Point2d & start, const Point2d & end,
  double half_width)
{
  validate_half_width(half_width);
  return distance_point_to_segment(point, start, end) <= half_width;
}

AxisAlignedRectangle capsule_bounding_box(
  const Point2d & start, const Point2d & end, double half_width)
{
  validate_point(start, "segment start");
  validate_point(end, "segment end");
  validate_half_width(half_width);

  const AxisAlignedRectangle bounds{
    std::min(start.x, end.x) - half_width,
    std::max(start.x, end.x) + half_width,
    std::min(start.y, end.y) - half_width,
    std::max(start.y, end.y) + half_width};
  if (!std::isfinite(bounds.x_min) || !std::isfinite(bounds.x_max) ||
    !std::isfinite(bounds.y_min) || !std::isfinite(bounds.y_max))
  {
    throw std::overflow_error("capsule bounding box is outside the finite double range");
  }
  return bounds;
}

bool capsule_fully_inside_rectangle(
  const Point2d & start, const Point2d & end, double half_width,
  const AxisAlignedRectangle & rectangle)
{
  validate_rectangle(rectangle);
  const AxisAlignedRectangle capsule = capsule_bounding_box(start, end, half_width);
  return capsule.x_min >= rectangle.x_min && capsule.x_max <= rectangle.x_max &&
         capsule.y_min >= rectangle.y_min && capsule.y_max <= rectangle.y_max;
}

}  // namespace tag_ch2
