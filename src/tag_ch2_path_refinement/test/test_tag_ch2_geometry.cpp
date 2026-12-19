#include "tag_ch2_path_refinement/tag_ch2_geometry.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>

namespace
{
using tag_ch2::Point2d;

void require(bool condition, const std::string & message)
{
  if (!condition) {
    throw std::runtime_error(message);
  }
}

void require_near(double actual, double expected, double tolerance, const std::string & message)
{
  if (std::abs(actual - expected) > tolerance) {
    throw std::runtime_error(
            message + ": expected " + std::to_string(expected) +
            ", got " + std::to_string(actual));
  }
}

template<typename Exception, typename Function>
void require_throws(Function function, const std::string & message)
{
  try {
    function();
  } catch (const Exception &) {
    return;
  }
  throw std::runtime_error(message);
}

// Independent numerical minimization over lambda in [0, 1]. This intentionally
// does not use the projection formula implemented by distance_point_to_segment.
double reference_distance(const Point2d & point, const Point2d & start, const Point2d & end)
{
  auto squared_distance = [&](long double lambda) {
      const long double x = (1.0L - lambda) * start.x + lambda * end.x;
      const long double y = (1.0L - lambda) * start.y + lambda * end.y;
      const long double dx = static_cast<long double>(point.x) - x;
      const long double dy = static_cast<long double>(point.y) - y;
      return dx * dx + dy * dy;
    };

  long double left = 0.0L;
  long double right = 1.0L;
  constexpr long double kGoldenRatioConjugate = 0.6180339887498948482L;
  long double x1 = right - kGoldenRatioConjugate * (right - left);
  long double x2 = left + kGoldenRatioConjugate * (right - left);
  long double f1 = squared_distance(x1);
  long double f2 = squared_distance(x2);
  for (int iteration = 0; iteration < 200; ++iteration) {
    if (f1 <= f2) {
      right = x2;
      x2 = x1;
      f2 = f1;
      x1 = right - kGoldenRatioConjugate * (right - left);
      f1 = squared_distance(x1);
    } else {
      left = x1;
      x1 = x2;
      f1 = f2;
      x2 = left + kGoldenRatioConjugate * (right - left);
      f2 = squared_distance(x2);
    }
  }
  const long double middle = (left + right) / 2.0L;
  const long double minimum = std::min(
    squared_distance(0.0L), std::min(squared_distance(middle), squared_distance(1.0L)));
  return static_cast<double>(std::sqrt(minimum));
}
}  // namespace

int main()
{
  using namespace tag_ch2;
  try {
    const Point2d a{0.0, 0.0};
    require(same_point_exact(a, {-0.0, 0.0}), "signed zero");
    require(!same_point_exact(a, {0.0, 1e-12}), "identity drift");
    require(same_point_near(a, {-1e-6, 1e-6}), "inclusive per-axis boundary");
    const double outside = std::nextafter(1e-6, 1.0);
    require(!same_point_near(a, {outside, 0}) && !same_point_near(a, {0, -outside}),
      "endpoint outside tolerance");
    const Point2d invalid{std::numeric_limits<double>::quiet_NaN(), 0};
    require(!same_point_exact(a, invalid) && !same_point_near(a, invalid), "NaN accepted");
    const Point2d b{4.0, 0.0};

    require_near(distance_point_to_segment({2.0, 1.0}, a, b), 1.0, 1.0e-12,
      "horizontal segment distance failed");
    require_near(distance_point_to_segment({5.0, 0.0}, a, b), 1.0, 1.0e-12,
      "finite-segment endpoint clamp failed");
    require_near(distance_point_to_segment({-1.0, 1.0}, a, b), std::sqrt(2.0), 1.0e-12,
      "diagonal distance beyond endpoint failed");
    require_near(distance_point_to_segment({4.0, 5.0}, {1.0, 1.0}, {1.0, 1.0}),
      5.0, 1.0e-12, "zero-length segment failed");

    const Point2d symmetry_points[]{{2.0, 3.0}, {-2.0, 1.0}, {8.0, -4.0}, {0.0, 0.0}};
    for (const Point2d & point : symmetry_points) {
      require_near(
        distance_point_to_segment(point, a, b), distance_point_to_segment(point, b, a),
        1.0e-12, "endpoint-swap invariance failed");
    }

    require(point_in_capsule({2.0, 0.5}, a, b, 1.0), "capsule interior rejected");
    require(point_in_capsule({2.0, 1.0}, a, b, 1.0), "capsule boundary rejected");
    require(!point_in_capsule({2.0, 1.1}, a, b, 1.0), "capsule exterior accepted");
    require(point_in_capsule({4.5, 0.0}, a, b, 1.0), "capsule end cap rejected");
    require(!point_in_capsule({5.1, 0.0}, a, b, 1.0), "end-cap exterior accepted");
    require(
      point_in_capsule({4.5, 0.0}, a, b, 1.0) ==
      point_in_capsule({4.5, 0.0}, b, a, 1.0),
      "capsule endpoint-swap invariance failed");
    require(point_in_capsule({1.5, 1.0}, {1.0, 1.0}, {1.0, 1.0}, 0.5),
      "degenerate capsule disk boundary rejected");
    require(point_in_capsule({2.0, 0.0}, a, b, 0.0), "zero-width segment point rejected");
    require(!point_in_capsule({2.0, 1.0e-12}, a, b, 0.0),
      "zero-width capsule accepted an off-segment point");

    const AxisAlignedRectangle bounds = capsule_bounding_box(a, b, 1.0);
    require_near(bounds.x_min, -1.0, 0.0, "bounding-box x_min failed");
    require_near(bounds.x_max, 5.0, 0.0, "bounding-box x_max failed");
    require_near(bounds.y_min, -1.0, 0.0, "bounding-box y_min failed");
    require_near(bounds.y_max, 1.0, 0.0, "bounding-box y_max failed");

    const AxisAlignedRectangle map{0.0, 10.0, 0.0, 10.0};
    require(capsule_fully_inside_rectangle({2.0, 5.0}, {8.0, 5.0}, 1.0, map),
      "interior corridor rejected");
    require(!capsule_fully_inside_rectangle({0.5, 5.0}, {8.0, 5.0}, 1.0, map),
      "left-truncated corridor accepted");
    require(!capsule_fully_inside_rectangle({2.0, 5.0}, {8.0, 9.5}, 1.0, map),
      "top-truncated corridor accepted");
    require(capsule_fully_inside_rectangle({1.0, 5.0}, {9.0, 5.0}, 1.0, map),
      "boundary-touching corridor rejected");
    require(
      capsule_fully_inside_rectangle({2.0, 5.0}, {8.0, 5.0}, 1.0, map) ==
      capsule_fully_inside_rectangle({8.0, 5.0}, {2.0, 5.0}, 1.0, map),
      "corridor containment endpoint-swap invariance failed");

    require_near(corridor_half_width(0.35, 0.15), 0.5, 1.0e-15,
      "corridor half-width sum failed");

    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double infinity = std::numeric_limits<double>::infinity();
    require_throws<std::invalid_argument>(
      [&]() {point_in_capsule({0.0, 0.0}, a, b, -1.0);},
      "negative half-width was not rejected");
    require_throws<std::invalid_argument>(
      [&]() {point_in_capsule({0.0, 0.0}, a, b, nan);},
      "NaN half-width was not rejected");
    require_throws<std::invalid_argument>(
      [&]() {point_in_capsule({0.0, 0.0}, a, b, infinity);},
      "infinite half-width was not rejected");
    require_throws<std::invalid_argument>(
      [&]() {distance_point_to_segment({nan, 0.0}, a, b);},
      "NaN coordinate was not rejected");
    require_throws<std::invalid_argument>(
      [&]() {capsule_bounding_box(a, {infinity, 0.0}, 1.0);},
      "infinite coordinate was not rejected");
    require_throws<std::invalid_argument>(
      [&]() {capsule_fully_inside_rectangle(a, b, 1.0, {1.0, 0.0, 0.0, 1.0});},
      "reversed rectangle bounds were not rejected");
    require_throws<std::invalid_argument>(
      [&]() {capsule_fully_inside_rectangle(a, b, 1.0, {0.0, infinity, 0.0, 1.0});},
      "non-finite rectangle bounds were not rejected");
    require_throws<std::invalid_argument>(
      [&]() {corridor_half_width(-0.1, 0.2);},
      "negative robot radius was not rejected");
    require_throws<std::overflow_error>(
      [&]() {
        capsule_bounding_box(
          {std::numeric_limits<double>::max(), 0.0},
          {std::numeric_limits<double>::max(), 0.0},
          std::numeric_limits<double>::max());
      },
      "bounding-box overflow was not rejected");

    std::mt19937 generator(20261030U);
    std::uniform_real_distribution<double> coordinate(-100.0, 100.0);
    for (int trial = 0; trial < 1000; ++trial) {
      const Point2d start{coordinate(generator), coordinate(generator)};
      Point2d end{coordinate(generator), coordinate(generator)};
      if (trial % 25 == 0) {
        end = start;
      }
      const Point2d point{coordinate(generator), coordinate(generator)};
      const double actual = distance_point_to_segment(point, start, end);
      const double expected = reference_distance(point, start, end);
      require_near(actual, expected, 2.0e-10, "random reference comparison failed");
      require_near(actual, distance_point_to_segment(point, end, start), 2.0e-12,
        "random endpoint-swap invariance failed");
    }
  } catch (const std::exception & error) {
    std::cerr << "test_tag_ch2_geometry: " << error.what() << '\n';
    return 1;
  }
  std::cout << std::setprecision(17)
            << "horizontal_distance="
            << distance_point_to_segment({2.0, 1.0}, {0.0, 0.0}, {4.0, 0.0}) << '\n'
            << "endpoint_distance="
            << distance_point_to_segment({5.0, 0.0}, {0.0, 0.0}, {4.0, 0.0}) << '\n'
            << "diagonal_endpoint_distance="
            << distance_point_to_segment({-1.0, 1.0}, {0.0, 0.0}, {4.0, 0.0}) << '\n'
            << "zero_length_distance="
            << distance_point_to_segment({4.0, 5.0}, {1.0, 1.0}, {1.0, 1.0}) << '\n';
  std::cout << "test_tag_ch2_geometry: PASS\n";
  return 0;
}
