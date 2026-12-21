#include "tag_ch2_path_refinement/tag_ch2_full_plancost.hpp"
#include "tag_ch2_path_refinement/tag_ch2_geometry.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <set>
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

bool same_spatial_geometry(const RollingGeometry & lhs, const RollingGeometry & rhs) noexcept
{
  constexpr double epsilon = 1.0e-12;
  return lhs.width == rhs.width && lhs.height == rhs.height &&
    std::abs(lhs.resolution - rhs.resolution) <= epsilon &&
    std::abs(lhs.origin_x - rhs.origin_x) <= epsilon &&
    std::abs(lhs.origin_y - rhs.origin_y) <= epsilon &&
    std::abs(lhs.origin_yaw - rhs.origin_yaw) <= epsilon;
}

Point2d node_position(const FullPlancostInput & input, std::size_t node)
{
  return node == 0U ? input.robot_position : input.candidates.at(node - 1U).position;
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

bool relation_identity_valid(
  const FullPlancostRelationResult & result, const FullPlancostInput & input,
  std::size_t source, std::size_t target)
{
  if (!result.identity_verified ||
    result.source_node != source || result.target_node != target ||
    result.session_id != input.session_id || result.batch_id != input.batch_id ||
    result.frame_id != input.frame_id || result.epoch != input.epoch)
  {
    return false;
  }
  if (result.verified_start && !same_point_near(*result.verified_start, node_position(input, source))) {
    return false;
  }
  if (result.verified_goal && !same_point_near(*result.verified_goal, node_position(input, target))) {
    return false;
  }
  return true;
}

enum class ProbeAction
{
  CONTINUE,
  RESTART,
  RETURN_RESULT
};

std::size_t count_submitted_in_matrix(const std::vector<FullPlancostRelationResult> & relations)
{
  return static_cast<std::size_t>(std::count_if(relations.begin(), relations.end(),
    [](const auto & item) {return item.action_submitted;}));
}

ProbeAction evaluate_validity_probe(
  const FullPlancostValidityProbe & validity_probe,
  const FullPlancostInputRefresh & refresh_input,
  const FullPlancostCleanup & cleanup,
  const FullPlancostConfig & config,
  FullPlancostInput & input,
  FullPlancostDecisionResult & result)
{
  if (!validity_probe) {return ProbeAction::CONTINUE;}
  const auto detail = validity_probe().classify_detail();
  result.last_map_change = detail;
  const auto change = detail.classification;
  if (change == RollingMapChange::NO_CHANGE) {
    return ProbeAction::CONTINUE;
  }
  if (change == RollingMapChange::CONTENT_UPDATED) {
    ++result.content_update_count;
    result.matrix_status = "ROLLING_PLANNER_MATRIX";
    return ProbeAction::CONTINUE;
  }
  if (cleanup && !cleanup()) {
    result.cleanup_unconfirmed = true;
    result.status = FullPlancostDecisionStatus::SAFETY_BLOCKED;
    result.reason = "SAFETY_BLOCKED:CLEANUP_UNCONFIRMED_DURING_MAP_CHANGE";
    return ProbeAction::RETURN_RESULT;
  }
  if (change == RollingMapChange::SOURCE_INVALID) {
    result.status = FullPlancostDecisionStatus::SAFETY_BLOCKED;
    result.reason = "SOURCE_INVALID:MISSING_MAP_OR_SOURCE";
    return ProbeAction::RETURN_RESULT;
  }
  if (change == RollingMapChange::FRAME_OR_EPOCH_INVALID) {
    if (detail.frame_mismatch || detail.source_identity_mismatch) {
      result.status = FullPlancostDecisionStatus::SAFETY_BLOCKED;
      result.reason = detail.frame_mismatch ?
        "FRAME_INCOMPATIBLE:SAFETY_BLOCKED" : "SOURCE_IDENTITY_MISMATCH:SAFETY_BLOCKED";
    } else {
      result.discarded_query_count += count_submitted_in_matrix(result.relation_results);
      result.status = FullPlancostDecisionStatus::MAP_REBUILD_REQUIRED;
      result.reason = "EPOCH_CHANGED:FRESH_INPUT_REQUIRED";
    }
    return ProbeAction::RETURN_RESULT;
  }
  // GEOMETRY_REBUILD_REQUIRED
  if (!refresh_input) {
    result.discarded_query_count += count_submitted_in_matrix(result.relation_results);
    result.status = FullPlancostDecisionStatus::MAP_REBUILD_REQUIRED;
    result.reason = "GEOMETRY_REBUILD_REQUIRED:FRESH_INPUT_REQUIRED";
    return ProbeAction::RETURN_RESULT;
  }
  if (result.geometry_rebuild_count >= config.max_geometry_rebuilds) {
    result.discarded_query_count += count_submitted_in_matrix(result.relation_results);
    result.status = FullPlancostDecisionStatus::MAP_REBUILD_REQUIRED;
    result.reason = "GEOMETRY_REBUILD_REQUIRED:BOUNDED_REFRESH_EXHAUSTED";
    return ProbeAction::RETURN_RESULT;
  }
  ++result.geometry_rebuild_count;
  auto refreshed = refresh_input();
  if (!refreshed || !valid_input(*refreshed)) {
    result.discarded_query_count += count_submitted_in_matrix(result.relation_results);
    result.status = FullPlancostDecisionStatus::MAP_REBUILD_REQUIRED;
    result.reason = "GEOMETRY_REBUILD_REQUIRED:FRESH_INPUT_INVALID";
    return ProbeAction::RETURN_RESULT;
  }
  result.discarded_query_count += count_submitted_in_matrix(result.relation_results);
  input = std::move(*refreshed);
  return ProbeAction::RESTART;
}

bool valid_solved_sequence(
  const CostMatrix & matrix,
  std::size_t candidate_count,
  std::size_t expected_horizon,
  std::size_t expected_first,
  const std::vector<std::size_t> & sequence,
  double expected_cost)
{
  if (expected_horizon == 0U || expected_horizon > candidate_count ||
    expected_first == 0U || expected_first > candidate_count ||
    sequence.size() != expected_horizon || sequence.front() != expected_first ||
    !finite_nonnegative(expected_cost))
  {
    return false;
  }
  std::set<std::size_t> seen;
  std::size_t current = 0U;
  double total_cost = 0.0;
  for (const std::size_t next : sequence) {
    if (next == 0U || next > candidate_count || !seen.insert(next).second) {
      return false;
    }
    const double step_cost = matrix(current, next);
    if (!finite_nonnegative(step_cost)) {
      return false;
    }
    total_cost += step_cost;
    current = next;
  }
  const double tolerance = 1.0e-9 * std::max({1.0, std::abs(total_cost), std::abs(expected_cost)});
  return std::abs(total_cost - expected_cost) <= tolerance;
}

std::string make_shortening_reason(bool clamped_by_m, bool shortened_by_infeasibility)
{
  if (clamped_by_m && shortened_by_infeasibility) {
    return "CANDIDATE_COUNT_BELOW_K_MAX_AND_EXACT_H_INFEASIBLE";
  }
  if (shortened_by_infeasibility) {
    return "EXACT_H_INFEASIBLE_SHORTENED_TO_MAX_FEASIBLE_K";
  }
  if (clamped_by_m) {
    return "CANDIDATE_COUNT_BELOW_K_MAX";
  }
  return "NONE";
}

bool check_expired_or_cancelled(
  const FullPlancostStopOrDeadline & expired_or_cancelled,
  const FullPlancostCleanup & cleanup,
  FullPlancostDecisionResult & result)
{
  if (!expired_or_cancelled || !expired_or_cancelled()) {return false;}
  if (cleanup && !cleanup()) {
    result.cleanup_unconfirmed = true;
    result.status = FullPlancostDecisionStatus::SAFETY_BLOCKED;
    result.reason = "SAFETY_BLOCKED:CLEANUP_UNCONFIRMED_AT_DEADLINE";
    return true;
  }
  result.status = FullPlancostDecisionStatus::PLANNER_TEMPORARY_FAILURE;
  result.reason = "DECISION_DEADLINE_OR_STOP_EXCEEDED";
  return true;
}
}  // namespace

bool RollingGeometry::operator==(const RollingGeometry & other) const noexcept
{
  return same_spatial_geometry(*this, other) && frame_id == other.frame_id;
}

RollingMapChangeDetail RollingDecisionValidity::classify_detail() const noexcept
{
  RollingMapChangeDetail detail;
  detail.source_missing = !source_present;
  if ((frozen_occupancy_geometry.has_value() != current_occupancy_geometry.has_value()) ||
    (frozen_cost_geometry.has_value() != current_cost_geometry.has_value()))
  {
    detail.source_missing = true;
  }
  detail.source_identity_mismatch = !source_identity_matches;
  detail.epoch_mismatch = !epoch_matches;
  detail.frame_mismatch = !frame_matches ||
    (frozen_geometry.frame_id != current_geometry.frame_id) ||
    (frozen_occupancy_geometry && current_occupancy_geometry &&
      frozen_occupancy_geometry->frame_id != current_occupancy_geometry->frame_id) ||
    (frozen_cost_geometry && current_cost_geometry &&
      frozen_cost_geometry->frame_id != current_cost_geometry->frame_id);

  if (frozen_occupancy_geometry && current_occupancy_geometry) {
    detail.occupancy_geometry_changed =
      !same_spatial_geometry(*frozen_occupancy_geometry, *current_occupancy_geometry);
  }
  if (frozen_cost_geometry && current_cost_geometry) {
    detail.cost_geometry_changed =
      !same_spatial_geometry(*frozen_cost_geometry, *current_cost_geometry);
  }
  detail.legacy_geometry_changed = !geometry_matches ||
    !same_spatial_geometry(frozen_geometry, current_geometry);

  detail.occupancy_content_changed = occupancy_content_changed ||
    (frozen_occupancy_content_version != current_occupancy_content_version);
  detail.cost_content_changed = cost_content_changed ||
    (frozen_cost_content_version != current_cost_content_version);
  detail.legacy_content_changed = frozen_content_version != current_content_version;

  if (detail.source_missing) {
    detail.classification = RollingMapChange::SOURCE_INVALID;
  } else if (detail.source_identity_mismatch || detail.frame_mismatch || detail.epoch_mismatch) {
    detail.classification = RollingMapChange::FRAME_OR_EPOCH_INVALID;
  } else if (detail.occupancy_geometry_changed || detail.cost_geometry_changed ||
    detail.legacy_geometry_changed)
  {
    detail.classification = RollingMapChange::GEOMETRY_REBUILD_REQUIRED;
  } else if (detail.occupancy_content_changed || detail.cost_content_changed ||
    detail.legacy_content_changed)
  {
    detail.classification = RollingMapChange::CONTENT_UPDATED;
  } else {
    detail.classification = RollingMapChange::NO_CHANGE;
  }
  return detail;
}

RollingMapChange RollingDecisionValidity::classify() const noexcept
{
  return classify_detail().classification;
}

FullPlancostDecisionResult run_full_plancost(
  const FullPlancostInput & initial_input,
  const FullPlancostConfig & config,
  const FullPlancostQuery & query,
  const FullPlancostValidityProbe & validity_probe,
  const FullPlancostInputRefresh & refresh_input,
  const FullPlancostCleanup & cleanup,
  const FullPlancostStopOrDeadline & expired_or_cancelled)
{
  if (!valid_input(initial_input) || !query || config.planning_horizon == 0U ||
    config.relative_cost_slack < 0.0 || config.orientation_weight < 0.0 ||
    !std::isfinite(config.relative_cost_slack) || !std::isfinite(config.orientation_weight)) {
    throw std::invalid_argument("invalid FULL_PLANCOST input or configuration");
  }
  FullPlancostDecisionResult result;
  result.episode_cumulative_query_count = config.episode_queries_used_before;
  FullPlancostInput input = initial_input;

  for (;;) {
    const std::size_t rebuild_base = result.geometry_rebuild_count;
    const std::size_t candidate_count = input.candidates.size();
    const std::size_t batch_cap_h = std::min(config.planning_horizon, candidate_count);
    const auto relations = all_relations(candidate_count);
    result.final_session_id = input.session_id;
    result.final_batch_id = input.batch_id;
    result.candidate_count = candidate_count;
    result.expected_relation_count = relations.size();
    result.configured_horizon = config.planning_horizon;
    result.batch_horizon_cap = batch_cap_h;
    result.effective_horizon = 0U;
    result.solved_horizon.reset();
    result.horizon_clamped_by_candidate_count = batch_cap_h < config.planning_horizon;
    result.horizon_shortened_by_infeasibility = false;
    result.horizon_shortening_reason = "NOT_EVALUATED";
    result.horizon_attempts.clear();
    result.solved_layer_first_targets.clear();
    result.competition.reset();
    result.first_goal_evaluation.reset();
    result.selected_first = 0U;
    result.selected_sequence.clear();
    result.planned_queries = 0U;
    result.trusted_unreachable_queries = 0U;
    result.unknown_queries = 0U;
    CostMatrix matrix(candidate_count);
    CostMatrix path_matrix(candidate_count);
    result.relation_results.clear();
    result.relation_results.reserve(relations.size());

    if (check_expired_or_cancelled(expired_or_cancelled, cleanup, result)) {return result;}

    // Insufficient remaining episode budget rejects before starting an impossible matrix.
    if (config.episode_query_limit > 0U &&
      (config.episode_queries_used_before + result.actually_submitted_query_count +
        relations.size() > config.episode_query_limit))
    {
      result.status = FullPlancostDecisionStatus::RESOURCE_EXHAUSTED;
      result.reason = "EPISODE_QUERY_BUDGET_EXHAUSTED_BEFORE_MATRIX";
      return result;
    }

    // 1. Initial input validity check before starting any query submissions.
    const auto initial_action = evaluate_validity_probe(
      validity_probe, refresh_input, cleanup, config, input, result);
    if (initial_action == ProbeAction::RETURN_RESULT) {return result;}
    if (initial_action == ProbeAction::RESTART) {continue;}

    bool restart = false;
    for (const auto & relation : relations) {
      if (check_expired_or_cancelled(expired_or_cancelled, cleanup, result)) {return result;}
      // 2. Check map/input validity before every Planner submission.
      const auto pre_submit_action = evaluate_validity_probe(
        validity_probe, refresh_input, cleanup, config, input, result);
      if (pre_submit_action == ProbeAction::RETURN_RESULT) {return result;}
      if (pre_submit_action == ProbeAction::RESTART) {
        restart = true;
        break;
      }

      if (config.max_queries > 0U && result.actually_submitted_query_count >= config.max_queries) {
        result.status = FullPlancostDecisionStatus::RESOURCE_EXHAUSTED;
        result.reason = "QUERY_BUDGET_EXHAUSTED";
        return result;
      }
      ++result.attempted_query_count;
      auto relation_result = query(relation.first, relation.second, input);
      if (relation_result.action_submitted) {
        ++result.submitted_queries;
        ++result.actually_submitted_query_count;
      } else {
        ++result.not_submitted_query_count;
      }
      if (relation_result.submission_uncertain) {
        ++result.submission_uncertain_query_count;
      }
      result.episode_cumulative_query_count =
        config.episode_queries_used_before + result.actually_submitted_query_count;

      if (relation_result.resource_exhausted) {
        result.relation_results.push_back(relation_result);
        result.status = FullPlancostDecisionStatus::RESOURCE_EXHAUSTED;
        result.reason = relation_result.reason.empty() ?
          "EPISODE_QUERY_BUDGET_EXHAUSTED" : relation_result.reason;
        return result;
      }

      if (!relation_result.cleanup_confirmed || relation_result.submission_uncertain ||
        (relation_result.action_submitted && !relation_result.action_terminal_confirmed)) {
        result.cleanup_unconfirmed = !relation_result.cleanup_confirmed || relation_result.submission_uncertain;
        result.relation_results.push_back(relation_result);
        result.status = FullPlancostDecisionStatus::SAFETY_BLOCKED;
        result.reason = relation_result.submission_uncertain ?
          "SAFETY_BLOCKED:SUBMISSION_UNCERTAIN" :
          (!relation_result.cleanup_confirmed ?
          "SAFETY_BLOCKED:PLANNER_CLEANUP_UNCONFIRMED" :
          "SAFETY_BLOCKED:ACTION_TERMINAL_UNCONFIRMED");
        return result;
      }
      if (!relation_result.identity_verified ||
        (relation_result.action_submitted &&
          !relation_identity_valid(relation_result, input, relation.first, relation.second))) {
        result.relation_results.push_back(relation_result);
        result.status = FullPlancostDecisionStatus::SAFETY_BLOCKED;
        result.reason = "SAFETY_BLOCKED:PLANNER_RESULT_IDENTITY_MISMATCH";
        return result;
      }
      if (relation_result.structural_invalid) {
        result.relation_results.push_back(relation_result);
        result.discarded_query_count += count_submitted_in_matrix(result.relation_results);
        result.status = FullPlancostDecisionStatus::MAP_REBUILD_REQUIRED;
        result.reason = relation_result.reason.empty() ?
          "MAP_REBUILD_REQUIRED:STRUCTURAL_INVALID_DURING_QUERY" : relation_result.reason;
        return result;
      }
      if (!relation_result.action_submitted) {
        relation_result.status = FullPlancostRelationStatus::UNKNOWN;
        ++result.unknown_queries;
      } else if (relation_result.status == FullPlancostRelationStatus::PLANNED &&
        finite_nonnegative(relation_result.path_length_m))
      {
        ++result.planned_queries;
        matrix(relation.first, relation.second) = relation_result.path_length_m;
        path_matrix(relation.first, relation.second) = relation_result.path_length_m;
      } else if (relation_result.status == FullPlancostRelationStatus::TRUSTED_UNREACHABLE) {
        ++result.trusted_unreachable_queries;
      } else {
        relation_result.status = FullPlancostRelationStatus::UNKNOWN;
        ++result.unknown_queries;
      }
      result.relation_results.push_back(relation_result);

      if (check_expired_or_cancelled(expired_or_cancelled, cleanup, result)) {return result;}

      // 3. Check map/input validity immediately after every Planner query (including the last).
      const auto post_query_action = evaluate_validity_probe(
        validity_probe, refresh_input, cleanup, config, input, result);
      if (post_query_action == ProbeAction::RETURN_RESULT) {return result;}
      if (post_query_action == ProbeAction::RESTART) {
        restart = true;
        break;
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
    // 4. Final map/input validity gate before DP & result selection.
    const auto pre_dp_action = evaluate_validity_probe(
      validity_probe, refresh_input, cleanup, config, input, result);
    if (pre_dp_action == ProbeAction::RETURN_RESULT) {return result;}
    if (pre_dp_action == ProbeAction::RESTART) {continue;}

    if (result.unknown_queries != 0U || result.relation_results.size() != relations.size()) {
      result.matrix_status = "PARTIAL_MATRIX";
      result.status = FullPlancostDecisionStatus::PARTIAL_MATRIX_UNUSABLE;
      result.reason = "PARTIAL_MATRIX_UNUSABLE:UNKNOWN_RELATION";
      return result;
    }
    result.matrix_status = result.content_update_count == 0U ?
      "FULL_MATRIX_RESOLVED" : "ROLLING_PLANNER_MATRIX";
    std::size_t winning_k = 0U;
    for (std::size_t k = batch_cap_h; k > 0U; --k) {
      if (k < batch_cap_h && check_expired_or_cancelled(expired_or_cancelled, cleanup, result)) {
        return result;
      }
      const auto dp_started = std::chrono::steady_clock::now();
      auto layer_competition = compute_first_target_competition(matrix, k);
      const double layer_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - dp_started).count();
      ++result.dp_solve_calls;
      result.dp_compute_time_ms += layer_ms;

      FullPlancostHorizonAttempt attempt;
      attempt.horizon = k;
      attempt.feasible = layer_competition.has_exact_k_sequence;
      attempt.dp_duration_ms = layer_ms;
      attempt.first_target_costs.reserve(candidate_count);
      for (std::size_t first = 1U; first <= candidate_count; ++first) {
        const double cost = first < layer_competition.costs.size() ?
          layer_competition.costs[first] : kInfinity;
        attempt.first_target_costs.push_back(cost);
        if (finite_nonnegative(cost)) {
          attempt.minimum_cost = std::min(attempt.minimum_cost, cost);
        }
      }
      result.horizon_attempts.push_back(std::move(attempt));
      if (layer_competition.has_exact_k_sequence) {
        winning_k = k;
        result.competition = std::move(layer_competition);
        break;
      }
    }
    if (winning_k == 0U || !result.competition || !result.competition->has_exact_k_sequence) {
      result.horizon_shortened_by_infeasibility = batch_cap_h > 0U;
      result.horizon_shortening_reason = "ALL_POSITIVE_HORIZONS_INFEASIBLE";
      result.status = FullPlancostDecisionStatus::NO_SAFE_TARGET;
      result.reason = "NO_EXACT_K_SEQUENCE:ALL_POSITIVE_HORIZONS_INFEASIBLE";
      return result;
    }

    const bool layer_shortened = winning_k < batch_cap_h;
    const std::string candidate_shortening_reason = make_shortening_reason(
      result.horizon_clamped_by_candidate_count, layer_shortened);

    std::vector<Point2d> points;
    points.reserve(candidate_count + 1U);
    points.push_back(input.robot_position);
    for (const auto & candidate : input.candidates) {points.push_back(candidate.position);}
    std::size_t candidate_selected_first = 0U;
    std::vector<std::size_t> candidate_selected_sequence;
    if (config.mode == FullPlancostMode::DP) {
      candidate_selected_first = result.competition->selected_first;
      const auto recon_started = std::chrono::steady_clock::now();
      candidate_selected_sequence = compute_fixed_first_sequence(
        matrix, winning_k, candidate_selected_first);
      result.dp_compute_time_ms += std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - recon_started).count();
      ++result.dp_solve_calls;

      double min_cost = kInfinity;
      for (std::size_t first = 1U; first <= candidate_count; ++first) {
        if (finite_nonnegative(result.competition->costs[first])) {
          min_cost = std::min(min_cost, result.competition->costs[first]);
        }
      }
      result.solved_layer_first_targets.reserve(candidate_count);
      for (std::size_t first = 1U; first <= candidate_count; ++first) {
        FullPlancostFirstTargetSummary summary;
        summary.first = first;
        summary.fixed_first_cost = result.competition->costs[first];
        summary.direct_distance_m = path_matrix(0U, first);
        summary.feasible_at_solved_horizon =
          finite_nonnegative(summary.fixed_first_cost) &&
          finite_nonnegative(summary.direct_distance_m);
        if (summary.feasible_at_solved_horizon && finite_nonnegative(min_cost)) {
          const double eps = 1.0e-12 * std::max({1.0, std::abs(summary.fixed_first_cost), std::abs(min_cost)});
          summary.in_cost_band = summary.fixed_first_cost <= min_cost + eps;
          summary.combined_score = -summary.fixed_first_cost;
        }
        result.solved_layer_first_targets.push_back(summary);
      }
    } else {
      DistanceOrientationConfig selector_config{config.relative_cost_slack, config.orientation_weight};
      selector_config.path_tangent = config.path_tangent;
      selector_config.reverse_guard = config.reverse_guard;
      selector_config.da_direction_gate = config.da_direction_gate;
      selector_config.bearings.resize(candidate_count + 1U);
      for (const auto & edge : result.relation_results) {
        if (edge.source_node == 0U && edge.status == FullPlancostRelationStatus::PLANNED) {
          selector_config.bearings.at(edge.target_node) = initial_bearing(edge.path);
        }
      }
      FirstGoalFusionMode fusion = FirstGoalFusionMode::DISTANCE_AND_DIRECTION;
      if (config.mode == FullPlancostMode::DISTANCE_ADVANTAGE) {fusion = FirstGoalFusionMode::DISTANCE_ADVANTAGE;}
      if (config.mode == FullPlancostMode::DIRECTION) {fusion = FirstGoalFusionMode::DIRECTION_ONLY;}
      result.first_goal_evaluation = evaluate_distance_orientation(
        matrix, path_matrix, points, result.competition->costs, input.robot_heading_rad,
        input.robot_heading_valid, selector_config, DistanceReferenceMode::FRONTIER_PROXY,
        fusion, {}, "PLANNER_PATH_LENGTH_METRES");

      result.solved_layer_first_targets.reserve(candidate_count);
      for (std::size_t first = 1U; first <= candidate_count; ++first) {
        FullPlancostFirstTargetSummary summary;
        summary.first = first;
        summary.fixed_first_cost = result.competition->costs[first];
        summary.direct_distance_m = path_matrix(0U, first);
        summary.feasible_at_solved_horizon =
          finite_nonnegative(summary.fixed_first_cost) &&
          finite_nonnegative(summary.direct_distance_m);
        for (const auto & scored : result.first_goal_evaluation->candidates) {
          if (scored.first == first) {
            summary.in_cost_band = scored.in_cost_band;
            if (scored.in_cost_band) {
              summary.distance_advantage_m = scored.distance_advantage_m;
              summary.direction_cos = scored.direction_cos;
              summary.combined_score = scored.combined_score;
            }
            break;
          }
        }
        result.solved_layer_first_targets.push_back(summary);
      }

      if (!result.first_goal_evaluation->feasible) {
        result.horizon_shortened_by_infeasibility = layer_shortened;
        result.horizon_shortening_reason = candidate_shortening_reason;
        result.status = FullPlancostDecisionStatus::NO_SAFE_TARGET;
        result.reason = "NO_ALLOWED_FIRST_TARGET";
        return result;
      }
      candidate_selected_first = result.first_goal_evaluation->selected_first;
      const auto recon_started = std::chrono::steady_clock::now();
      candidate_selected_sequence = compute_fixed_first_sequence(
        matrix, winning_k, candidate_selected_first);
      result.dp_compute_time_ms += std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - recon_started).count();
      ++result.dp_solve_calls;
    }

    const double expected_first_cost =
      (candidate_selected_first >= 1U && candidate_selected_first <= candidate_count) ?
      result.competition->costs[candidate_selected_first] : kInfinity;
    if (!valid_solved_sequence(
        matrix, candidate_count, winning_k, candidate_selected_first,
        candidate_selected_sequence, expected_first_cost))
    {
      result.horizon_shortened_by_infeasibility = layer_shortened;
      result.horizon_shortening_reason = candidate_shortening_reason;
      result.status = FullPlancostDecisionStatus::SAFETY_BLOCKED;
      result.reason = "SELECTED_FIRST_TARGET_INVALID";
      return result;
    }
    // 5. Post-DP final deadline/cancel and structural validity gate before returning DECISION_SELECTED.
    if (check_expired_or_cancelled(expired_or_cancelled, cleanup, result)) {return result;}
    const auto post_dp_action = evaluate_validity_probe(
      validity_probe, refresh_input, cleanup, config, input, result);
    if (post_dp_action == ProbeAction::RETURN_RESULT) {return result;}
    if (post_dp_action == ProbeAction::RESTART) {
      result.competition.reset();
      result.first_goal_evaluation.reset();
      result.horizon_attempts.clear();
      result.solved_layer_first_targets.clear();
      continue;
    }

    result.effective_horizon = winning_k;
    result.solved_horizon = winning_k;
    result.horizon_shortened_by_infeasibility = layer_shortened;
    result.horizon_shortening_reason = candidate_shortening_reason;
    result.selected_first = candidate_selected_first;
    result.selected_sequence = std::move(candidate_selected_sequence);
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
    case FullPlancostDecisionStatus::RESOURCE_EXHAUSTED: return "RESOURCE_EXHAUSTED";
  }
  return "UNKNOWN";
}

}  // namespace tag_ch2
