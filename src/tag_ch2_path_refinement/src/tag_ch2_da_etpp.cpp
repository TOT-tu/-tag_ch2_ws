#include "tag_ch2_path_refinement/tag_ch2_da_etpp.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace tag_ch2
{
std::vector<Point2d> path_prefix(const std::vector<Point2d> & path, double length)
{
  std::vector<Point2d> out;
  if (!std::isfinite(length) || length <= 0.0) {return out;}
  for (const auto & p : path) {
    if (!std::isfinite(p.x) || !std::isfinite(p.y)) {return {};}
    if (!out.empty()) {
      const auto a = out.back();
      const double d = std::hypot(p.x - a.x, p.y - a.y);
      if (!std::isfinite(d)) {return {};}
      if (d == 0.0) {continue;}
      if (d >= length) {
        out.push_back({a.x + (p.x - a.x) * (length/d), a.y + (p.y - a.y) * (length/d)});
        break;
      }
      length -= d;
    }
    out.push_back(p);
  }
  return out;
}

std::optional<double> initial_bearing(const std::vector<Point2d> & path)
{
  const auto chord = path_prefix(path, 0.75);
  if (chord.size() < 2U) {return std::nullopt;}
  const double x = chord.back().x - chord.front().x;
  const double y = chord.back().y - chord.front().y;
  if (std::hypot(x, y) < 0.30) {return std::nullopt;}
  return std::atan2(y, x);
}

namespace
{
bool finite_nonnegative(double value)
{
  return std::isfinite(value) && value >= 0.0;
}

double tie_epsilon(double lhs, double rhs)
{
  return 1.0e-12 * std::max({1.0, std::abs(lhs), std::abs(rhs)});
}
}  // namespace

DistanceOrientationEvaluation evaluate_distance_orientation(
  const CostMatrix & unified_costs,
  const CostMatrix & path_m,
  const std::vector<Point2d> & points,
  const std::vector<double> & fixed_first_dp_cost,
  double motion_heading_rad,
  bool motion_heading_valid,
  const DistanceOrientationConfig & config,
  DistanceReferenceMode reference_mode,
  FirstGoalFusionMode fusion_mode,
  const std::vector<double> & reference_distances_m,
  std::string physical_distance_source)
{
  const std::size_t m = unified_costs.candidate_count();
  if (m == 0U || path_m.candidate_count() != m || points.size() != m + 1U ||
    fixed_first_dp_cost.size() != m + 1U || config.relative_cost_slack < 0.0 ||
    config.orientation_weight < 0.0 || !std::isfinite(config.relative_cost_slack) ||
    !std::isfinite(config.orientation_weight) ||
    (!reference_distances_m.empty() && reference_distances_m.size() != m + 1U)) {
    throw std::invalid_argument("invalid distance-orientation selector input");
  }

  DistanceOrientationEvaluation result;
  result.reference_mode = reference_mode;
  result.fusion_mode = fusion_mode;
  result.physical_distance_source = std::move(physical_distance_source);
  result.candidates.reserve(m);
  bool tangent = config.path_tangent && motion_heading_valid &&
    (fusion_mode == FirstGoalFusionMode::DIRECTION_ONLY ||
    fusion_mode == FirstGoalFusionMode::DISTANCE_AND_DIRECTION);
  for (std::size_t first = 1U; first <= m; ++first) {
    if (finite_nonnegative(fixed_first_dp_cost[first])) {
      result.minimum_fixed_first_cost = std::min(
        result.minimum_fixed_first_cost, fixed_first_dp_cost[first]);
    }
  }
  if (!finite_nonnegative(result.minimum_fixed_first_cost)) {
    return result;
  }
  for (std::size_t first = 1U; first <= m; ++first) {
    const double direct = path_m(0U, first);
    const double fixed = fixed_first_dp_cost[first];
    if (finite_nonnegative(direct) && finite_nonnegative(fixed) &&
      fixed <= (1.0 + config.relative_cost_slack) * result.minimum_fixed_first_cost +
      tie_epsilon(fixed, result.minimum_fixed_first_cost)) {
      result.distance_normalizer_m = std::max(result.distance_normalizer_m, direct);
      if (first >= config.bearings.size() || !config.bearings[first] ||
        !std::isfinite(*config.bearings[first])) {tangent = false;}
    }
  }
  for (std::size_t first = 1U; first <= m; ++first) {
    const double direct = path_m(0U, first);
    const double fixed = fixed_first_dp_cost[first];
    if (!finite_nonnegative(direct) || !finite_nonnegative(fixed)) {
      continue;
    }
    FirstGoalScore score;
    score.first = first;
    score.fixed_first_cost = fixed;
    score.direct_distance_m = direct;
    score.in_cost_band = fixed <= (1.0 + config.relative_cost_slack) *
      result.minimum_fixed_first_cost + tie_epsilon(fixed, result.minimum_fixed_first_cost);
    if (!score.in_cost_band) {
      result.candidates.push_back(score);
      continue;
    }
    double mean_reference = 0.0;
    std::size_t reference_count = 0U;
    if (reference_mode == DistanceReferenceMode::FREE_SPACE_MEAN &&
      !reference_distances_m.empty() && finite_nonnegative(reference_distances_m[first])) {
      mean_reference = reference_distances_m[first];
      reference_count = 1U;
    } else {
      for (std::size_t other = 1U; other <= m; ++other) {
        if (other == first || !finite_nonnegative(path_m(first, other))) {continue;}
        mean_reference += path_m(first, other);
        ++reference_count;
      }
    }
    if (reference_count == 0U) {
      mean_reference = direct;
      reference_count = 1U;
    }
    score.mean_reference_distance_m = mean_reference / static_cast<double>(reference_count);
    score.distance_advantage_m = score.mean_reference_distance_m - direct;
    score.direction_cos = 0.0;
    if (tangent) {
      score.tangent_used = true;
      score.direction_status = DirectionEvaluationStatus::VALID;
      score.direction_cos = std::cos(*config.bearings[first] - motion_heading_rad);
    } else if (!motion_heading_valid) {
      score.direction_status = DirectionEvaluationStatus::NEUTRAL_NO_MOTION_HISTORY;
    } else {
      const double dx = points[first].x - points[0].x;
      const double dy = points[first].y - points[0].y;
      if (std::hypot(dx, dy) <= 1.0e-12) {
        score.direction_status = DirectionEvaluationStatus::NEUTRAL_ZERO_DISPLACEMENT;
      } else {
        score.direction_status = DirectionEvaluationStatus::VALID;
        score.direction_cos = std::cos(std::atan2(dy, dx) - motion_heading_rad);
      }
    }
    const double normalized_da = score.distance_advantage_m / result.distance_normalizer_m;
    switch (fusion_mode) {
      case FirstGoalFusionMode::DP_ONLY:
        score.combined_score = -fixed;
        break;
      case FirstGoalFusionMode::DISTANCE_ADVANTAGE:
        score.combined_score = normalized_da;
        break;
      case FirstGoalFusionMode::DIRECTION_ONLY:
        score.combined_score = score.direction_cos;
        break;
      case FirstGoalFusionMode::DISTANCE_AND_DIRECTION:
        score.combined_score = normalized_da + config.orientation_weight * score.direction_cos;
        break;
    }
    result.candidates.push_back(score);
  }
  const auto better = [](const FirstGoalScore & lhs, const FirstGoalScore & rhs) {
      if (lhs.combined_score > rhs.combined_score + tie_epsilon(lhs.combined_score, rhs.combined_score)) {
        return true;
      }
      if (std::abs(lhs.combined_score - rhs.combined_score) <=
        tie_epsilon(lhs.combined_score, rhs.combined_score)) {
        if (lhs.fixed_first_cost < rhs.fixed_first_cost - tie_epsilon(lhs.fixed_first_cost, rhs.fixed_first_cost)) {
          return true;
        }
        return std::abs(lhs.fixed_first_cost - rhs.fixed_first_cost) <=
          tie_epsilon(lhs.fixed_first_cost, rhs.fixed_first_cost) && lhs.first < rhs.first;
      }
      return false;
    };
  std::optional<FirstGoalScore> selected;
  const bool guard = tangent && config.reverse_guard &&
    std::any_of(result.candidates.begin(), result.candidates.end(), [](const auto & item) {
      return item.in_cost_band && item.direction_cos >= -0.5 - 1e-12;
    });
  // Compare with the physical DP minimum before applying the reverse guard.
  const FirstGoalScore * baseline = nullptr;
  for (const auto & item : result.candidates) {
    if (item.in_cost_band && (!baseline || item.fixed_first_cost < baseline->fixed_first_cost)) {
      baseline = &item;
    }
  }
  const bool gated = config.da_direction_gate &&
    fusion_mode == FirstGoalFusionMode::DISTANCE_AND_DIRECTION && baseline;
  std::optional<FirstGoalScore> fallback;
  for (auto & candidate : result.candidates) {
    candidate.reverse_excluded = guard && candidate.in_cost_band &&
      candidate.direction_cos < -0.5 - 1e-12;
    if (candidate.reverse_excluded) {continue;}
    if (!candidate.in_cost_band) {continue;}
    if (gated) {
      if (!fallback || candidate.fixed_first_cost < fallback->fixed_first_cost) {
        fallback = candidate;
      }
      if (candidate.first != baseline->first &&
        (!tangent || candidate.direction_cos <= baseline->direction_cos + 1e-5)) {continue;}
    }
    if (!selected || better(candidate, *selected)) {selected = candidate;}
  }
  if (!selected && fallback) {selected = fallback;}
  if (selected) {
    result.feasible = true;
    result.selected_first = selected->first;
  }
  return result;
}

const char * to_string(DistanceReferenceMode value) noexcept
{
  switch (value) {
    case DistanceReferenceMode::FRONTIER_PROXY: return "FRONTIER_PROXY";
    case DistanceReferenceMode::FREE_SPACE_MEAN: return "FREE_SPACE_MEAN";
  }
  return "UNKNOWN";
}

const char * to_string(DirectionEvaluationStatus value) noexcept
{
  switch (value) {
    case DirectionEvaluationStatus::VALID: return "VALID";
    case DirectionEvaluationStatus::NEUTRAL_NO_MOTION_HISTORY: return "NEUTRAL_NO_MOTION_HISTORY";
    case DirectionEvaluationStatus::NEUTRAL_ZERO_DISPLACEMENT: return "NEUTRAL_ZERO_DISPLACEMENT";
  }
  return "UNKNOWN";
}

const char * to_string(FirstGoalFusionMode value) noexcept
{
  switch (value) {
    case FirstGoalFusionMode::DP_ONLY: return "DP_ONLY";
    case FirstGoalFusionMode::DISTANCE_ADVANTAGE: return "DISTANCE_ADVANTAGE";
    case FirstGoalFusionMode::DIRECTION_ONLY: return "DIRECTION_ONLY";
    case FirstGoalFusionMode::DISTANCE_AND_DIRECTION: return "DISTANCE_AND_DIRECTION";
  }
  return "UNKNOWN";
}

}  // namespace tag_ch2
