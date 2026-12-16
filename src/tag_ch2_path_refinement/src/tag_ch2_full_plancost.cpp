#include "tag_ch2_path_refinement/tag_ch2_full_plancost.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace tag_ch2
{
namespace
{
bool finite_nonnegative(double value)
{
  return std::isfinite(value) && value >= 0.0;
}

bool valid_input(const FullPlancostInput & input)
{
  if (input.session_id.empty() || input.batch_id == 0U || input.source_revision.empty() ||
    input.frame_id.empty() || input.candidates.empty() || input.candidates.size() > 63U) {
    return false;
  }
  for (const auto & candidate : input.candidates) {
    if (!std::isfinite(candidate.position.x) || !std::isfinite(candidate.position.y)) {return false;}
  }
  return std::isfinite(input.robot_position.x) && std::isfinite(input.robot_position.y);
}

std::vector<std::pair<std::size_t, std::size_t>> all_relations(std::size_t m)
{
  std::vector<std::pair<std::size_t, std::size_t>> result;
  result.reserve(m * m);
  for (std::size_t target = 1U; target <= m; ++target) {
    result.emplace_back(0U, target);
  }
  for (std::size_t source = 1U; source <= m; ++source) {
    for (std::size_t target = 1U; target <= m; ++target) {
      if (source != target) {result.emplace_back(source, target);}
    }
  }
  return result;
}

bool trusted_result(const FullPlancostRelationResult & result, const FullPlancostInput & input,
  std::size_t source, std::size_t target)
{
  if (result.source_node != source || result.target_node != target ||
    result.session_id != input.session_id || result.batch_id != input.batch_id ||
    result.frame_id != input.frame_id || result.epoch != input.epoch ||
    !result.action_terminal_confirmed || !result.cleanup_confirmed) {return false;}
  return result.status == FullPlancostRelationStatus::TRUSTED_UNREACHABLE ||
    (result.status == FullPlancostRelationStatus::PLANNED && finite_nonnegative(result.path_length_m));
}
}  // namespace

bool RollingGeometry::operator==(const RollingGeometry & other) const noexcept
{
  constexpr double epsilon = 1.0e-12;
  return width == other.width && height == other.height &&
    std::abs(resolution - other.resolution) <= epsilon &&
    std::abs(origin_x - other.origin_x) <= epsilon &&
    std::abs(origin_y - other.origin_y) <= epsilon &&
    std::abs(origin_yaw - other.origin_yaw) <= epsilon && frame_id == other.frame_id;
}

RollingMapChange RollingDecisionValidity::classify() const noexcept
{
  if (!source_present) {return RollingMapChange::SOURCE_INVALID;}
  if (!source_identity_matches || !frame_matches || !epoch_matches) {
    return RollingMapChange::FRAME_OR_EPOCH_INVALID;
  }
  if (frozen_geometry != current_geometry) {return RollingMapChange::GEOMETRY_REBUILD_REQUIRED;}
  if (frozen_content_version != current_content_version) {
    return RollingMapChange::CONTENT_UPDATED;
  }
  return RollingMapChange::NO_CHANGE;
}

FullPlancostDecisionResult run_full_plancost(
  const FullPlancostInput & initial_input,
  const FullPlancostConfig & config,
  const FullPlancostQuery & query,
  const FullPlancostValidityProbe & validity_probe,
  const FullPlancostInputRefresh & refresh_input,
  const FullPlancostCleanup & cleanup)
{
  if (!valid_input(initial_input) || !query || config.planning_horizon == 0U ||
    config.relative_cost_slack < 0.0 || config.orientation_weight < 0.0 ||
    !std::isfinite(config.relative_cost_slack) || !std::isfinite(config.orientation_weight)) {
    throw std::invalid_argument("invalid FULL_PLANCOST input or configuration");
  }
  FullPlancostDecisionResult result;
  FullPlancostInput input = initial_input;
  const auto relations = all_relations(input.candidates.size());
  result.candidate_count = input.candidates.size();
  result.expected_relation_count = relations.size();
  result.effective_horizon = std::min(config.planning_horizon, input.candidates.size());
  const std::size_t query_limit = config.max_queries == 0U ? relations.size() : config.max_queries;

  for (;;) {
    const std::size_t rebuild_base = result.geometry_rebuild_count;
    CostMatrix matrix(input.candidates.size());
    CostMatrix path_matrix(input.candidates.size());
    result.relation_results.clear();
    result.relation_results.reserve(relations.size());
    bool restart = false;
    for (const auto & relation : relations) {
      if (validity_probe) {
        const auto change = validity_probe().classify();
        if (change == RollingMapChange::CONTENT_UPDATED) {
          ++result.content_update_count;
          result.matrix_status = "ROLLING_PLANNER_MATRIX";
        } else if (change == RollingMapChange::GEOMETRY_REBUILD_REQUIRED) {
          if (result.geometry_rebuild_count >= config.max_geometry_rebuilds || !refresh_input ||
            (cleanup && !cleanup())) {
            result.status = FullPlancostDecisionStatus::MAP_REBUILD_REQUIRED;
            result.reason = "GEOMETRY_REBUILD_REQUIRED:BOUNDED_REFRESH_EXHAUSTED";
            return result;
          }
          ++result.geometry_rebuild_count;
          auto refreshed = refresh_input();
          if (!refreshed || !valid_input(*refreshed)) {
            result.status = FullPlancostDecisionStatus::MAP_REBUILD_REQUIRED;
            result.reason = "GEOMETRY_REBUILD_REQUIRED:FRESH_INPUT_INVALID";
            return result;
          }
          input = std::move(*refreshed);
          result.effective_horizon = std::min(config.planning_horizon, input.candidates.size());
          restart = true;
          break;
        } else if (change == RollingMapChange::FRAME_OR_EPOCH_INVALID ||
          change == RollingMapChange::SOURCE_INVALID) {
          result.status = FullPlancostDecisionStatus::MAP_REBUILD_REQUIRED;
          result.reason = std::string(to_string(change)) + ":FRESH_INPUT_REQUIRED";
          return result;
        }
      }
      if (result.submitted_queries >= query_limit) {
        result.status = FullPlancostDecisionStatus::PLANNER_TEMPORARY_FAILURE;
        result.reason = "QUERY_BUDGET_EXHAUSTED";
        return result;
      }
      ++result.submitted_queries;
      auto relation_result = query(relation.first, relation.second, input);
      if (!trusted_result(relation_result, input, relation.first, relation.second)) {
        relation_result.status = FullPlancostRelationStatus::UNKNOWN;
        ++result.unknown_queries;
      } else if (relation_result.status == FullPlancostRelationStatus::PLANNED) {
        ++result.planned_queries;
      } else {
        ++result.trusted_unreachable_queries;
      }
      result.relation_results.push_back(relation_result);
      if (relation_result.status == FullPlancostRelationStatus::PLANNED) {
        matrix(relation.first, relation.second) = relation_result.path_length_m;
        path_matrix(relation.first, relation.second) = relation_result.path_length_m;
      }
    }
    if (restart) {
      if (result.geometry_rebuild_count == rebuild_base) {
        result.status = FullPlancostDecisionStatus::MAP_REBUILD_REQUIRED;
        result.reason = "GEOMETRY_REBUILD_REQUIRED:REBUILD_NOT_STARTED";
        return result;
      }
      continue;
    }
    if (result.unknown_queries != 0U || result.relation_results.size() != relations.size()) {
      result.matrix_status = "PARTIAL_MATRIX";
      result.status = FullPlancostDecisionStatus::PARTIAL_MATRIX_UNUSABLE;
      result.reason = "PARTIAL_MATRIX_UNUSABLE:UNKNOWN_RELATION";
      return result;
    }
    result.matrix_status = result.content_update_count == 0U ?
      "FULL_MATRIX_RESOLVED" : "ROLLING_PLANNER_MATRIX";
    result.competition = compute_first_target_competition(matrix, result.effective_horizon);
    if (!result.competition->has_exact_k_sequence) {
      result.status = FullPlancostDecisionStatus::NO_SAFE_TARGET;
      result.reason = "NO_EXACT_K_SEQUENCE";
      return result;
    }
    std::vector<Point2d> points;
    points.reserve(input.candidates.size() + 1U);
    points.push_back(input.robot_position);
    for (const auto & candidate : input.candidates) {points.push_back(candidate.position);}
    if (config.mode == FullPlancostMode::DP) {
      result.selected_first = result.competition->selected_first;
      result.selected_sequence = result.competition->selected_sequence;
    } else {
      DistanceOrientationConfig selector_config{config.relative_cost_slack, config.orientation_weight};
      FirstGoalFusionMode fusion = FirstGoalFusionMode::DISTANCE_AND_DIRECTION;
      if (config.mode == FullPlancostMode::DISTANCE_ADVANTAGE) {fusion = FirstGoalFusionMode::DISTANCE_ADVANTAGE;}
      if (config.mode == FullPlancostMode::DIRECTION) {fusion = FirstGoalFusionMode::DIRECTION_ONLY;}
      result.first_goal_evaluation = evaluate_distance_orientation(
        matrix, path_matrix, points, result.competition->costs, input.robot_heading_rad,
        input.robot_heading_valid, selector_config, DistanceReferenceMode::FRONTIER_PROXY,
        fusion, {}, "PLANNER_PATH_LENGTH_METRES");
      if (!result.first_goal_evaluation->feasible) {
        result.status = FullPlancostDecisionStatus::NO_SAFE_TARGET;
        result.reason = "NO_ALLOWED_FIRST_TARGET";
        return result;
      }
      result.selected_first = result.first_goal_evaluation->selected_first;
      result.selected_sequence = compute_fixed_first_sequence(
        matrix, result.effective_horizon, result.selected_first);
    }
    if (result.selected_first == 0U || result.selected_first > input.candidates.size() ||
      result.selected_sequence.size() != result.effective_horizon) {
      result.status = FullPlancostDecisionStatus::SAFETY_BLOCKED;
      result.reason = "SELECTED_FIRST_TARGET_INVALID";
      return result;
    }
    result.status = FullPlancostDecisionStatus::DECISION_SELECTED;
    result.reason = "FULL_MATRIX_RESOLVED_AND_EXACT_K_SELECTED";
    return result;
  }
}

const char * to_string(FullPlancostMode value) noexcept
{
  switch (value) {
    case FullPlancostMode::DP: return "FULL_PLANCOST_DP_V1";
    case FullPlancostMode::DISTANCE_ADVANTAGE: return "FULL_PLANCOST_DA_V1";
    case FullPlancostMode::DIRECTION: return "FULL_PLANCOST_DIRECTION_V1";
    case FullPlancostMode::DISTANCE_AND_DIRECTION: return "FULL_PLANCOST_DA_DIRECTION_V1";
  }
  return "UNKNOWN";
}

const char * to_string(RollingMapChange value) noexcept
{
  switch (value) {
    case RollingMapChange::NO_CHANGE: return "NO_CHANGE";
    case RollingMapChange::CONTENT_UPDATED: return "CONTENT_UPDATED";
    case RollingMapChange::GEOMETRY_REBUILD_REQUIRED: return "GEOMETRY_REBUILD_REQUIRED";
    case RollingMapChange::FRAME_OR_EPOCH_INVALID: return "FRAME_OR_EPOCH_INVALID";
    case RollingMapChange::SOURCE_INVALID: return "SOURCE_INVALID";
  }
  return "UNKNOWN";
}

const char * to_string(FullPlancostRelationStatus value) noexcept
{
  switch (value) {
    case FullPlancostRelationStatus::PLANNED: return "PLANNED";
    case FullPlancostRelationStatus::TRUSTED_UNREACHABLE: return "TRUSTED_UNREACHABLE";
    case FullPlancostRelationStatus::UNKNOWN: return "UNKNOWN";
  }
  return "UNKNOWN";
}

const char * to_string(FullPlancostDecisionStatus value) noexcept
{
  switch (value) {
    case FullPlancostDecisionStatus::DECISION_SELECTED: return "DECISION_SELECTED";
    case FullPlancostDecisionStatus::MAP_REBUILD_REQUIRED: return "MAP_REBUILD_REQUIRED";
    case FullPlancostDecisionStatus::PLANNER_TEMPORARY_FAILURE: return "PLANNER_TEMPORARY_FAILURE";
    case FullPlancostDecisionStatus::PARTIAL_MATRIX_UNUSABLE: return "PARTIAL_MATRIX_UNUSABLE";
    case FullPlancostDecisionStatus::NO_SAFE_TARGET: return "NO_SAFE_TARGET";
    case FullPlancostDecisionStatus::SAFETY_BLOCKED: return "SAFETY_BLOCKED";
  }
  return "UNKNOWN";
}

}  // namespace tag_ch2
