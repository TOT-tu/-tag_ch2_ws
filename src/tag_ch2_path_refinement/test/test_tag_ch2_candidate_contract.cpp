#include "tag_ch2_path_refinement/tag_ch2_candidate_contract.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <memory>
#include <numeric>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
using namespace tag_ch2;

static_assert(std::is_same_v<
  decltype(std::declval<const CandidatePoolSnapshot &>().candidates()),
  const std::vector<CandidatePoolEntry> &>);
static_assert(std::is_same_v<
  decltype(CandidatePoolBuildResult{}.snapshot),
  std::shared_ptr<const CandidatePoolSnapshot>>);
static_assert(!std::is_copy_assignable_v<CandidatePoolSnapshot>);

void require(bool condition, const std::string & message)
{
  if (!condition) {
    throw std::runtime_error(message);
  }
}

void require_near(double actual, double expected, const std::string & message)
{
  const double scale = std::max({1.0, std::abs(actual), std::abs(expected)});
  if (!std::isfinite(actual) || !std::isfinite(expected) ||
    std::abs(actual - expected) > 1.0e-12 * scale)
  {
    throw std::runtime_error(message);
  }
}

bool same_point(const Point2d & lhs, const Point2d & rhs)
{
  return lhs.x == rhs.x && lhs.y == rhs.y;
}

CandidateSourceVersionMetadata complete_source_version(std::uint64_t base = 10U)
{
  return {base, base + 1U, base + 2U, base + 3U, base + 4U,
    static_cast<std::int64_t>(base + 5U)};
}

CandidatePoolBuildRequest make_request()
{
  CandidatePoolBuildRequest request;
  request.candidate_pool_snapshot_id = 7001U;
  request.map_geometry = {40U, 40U, 1.0, {0.0, 0.0}, 0.0};
  request.map_frame_id = "map";
  request.robot_pose = {{1.0, 1.0}, 0.25, "map", 123456789, "synthetic_tf", 9U};
  request.batch_metadata.source_kind = CandidateSourceKind::SYNTHETIC;
  request.batch_metadata.source_label = "synthetic candidate batch";
  request.batch_metadata.processing_mode = CandidateProcessingMode::NORMAL;
  request.batch_metadata.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
  request.max_candidates = 12U;
  request.unified_cost.distance_weight = 2.0;
  request.unified_cost.sensor_range = 0.5;
  request.unified_cost.gain_exponent = 0.5;
  request.unified_cost.endpoint_policy = EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED;
  request.unified_cost.start_tolerance = 0.1;
  request.unified_cost.goal_tolerance = 0.2;
  request.unified_cost.epsilon = 1.0e-9;
  request.parameter_version = 41U;
  request.map_association.status = SourceAssociationStatus::NOT_VERIFIED;
  request.map_association.frame_id = "map";
  request.map_association.verification_evidence = "synthetic input; no runtime binding";
  return request;
}

CandidateInput make_candidate(
  std::size_t source_index, Point2d position, std::int64_t frontier_size = 10,
  std::optional<std::string> source_id = std::nullopt)
{
  CandidateInput candidate;
  candidate.source_index = source_index;
  candidate.source_id = std::move(source_id);
  candidate.centroid = position;
  candidate.center_point = position;
  candidate.goal_point = position;
  candidate.frontier_size = frontier_size;
  candidate.source_frame_id = "map";
  candidate.source_kind = CandidateSourceKind::SYNTHETIC;
  candidate.processing_mode = CandidateProcessingMode::NORMAL;
  candidate.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
  return candidate;
}

const CandidatePoolSnapshot & require_snapshot(
  const CandidatePoolBuildResult & result, CandidatePoolBuildStatus expected,
  const std::string & context)
{
  require(result.status == expected, context + ": unexpected build status");
  require(result.snapshot != nullptr, context + ": snapshot is missing");
  return *result.snapshot;
}

void require_rejected(
  const CandidatePoolBuildResult & result, CandidateRejectionReason reason,
  const std::string & context)
{
  const CandidatePoolSnapshot & snapshot = require_snapshot(
    result, CandidatePoolBuildStatus::EMPTY, context);
  require(snapshot.candidates().empty(), context + ": rejected candidate entered the pool");
  require(snapshot.rejected_candidates().size() == 1U, context + ": rejection was not recorded");
  require(snapshot.rejected_candidates().front().reason == reason,
    context + ": wrong rejection reason");
}

const DirectedAccessRelation & find_relation(
  const CandidatePoolSnapshot & snapshot, std::size_t source, std::size_t target)
{
  const auto found = std::find_if(
    snapshot.relations().begin(), snapshot.relations().end(),
    [source, target](const DirectedAccessRelation & relation) {
      return relation.source_node_id == source && relation.target_node_id == target;
    });
  require(found != snapshot.relations().end(), "required directed relation is missing");
  return *found;
}

void test_normalization_and_validation()
{
  // Requirements 1-3: goal preference, missing-goal fallback, and invalid-goal fallback.
  CandidatePoolBuildRequest request = make_request();
  CandidateInput candidate = make_candidate(0U, {2.0, 2.0}, 10, "frontier-a");
  candidate.centroid = {2.5, 2.5};
  candidate.center_point = {3.0, 3.0};
  candidate.goal_point = Point2d{4.0, 4.0};
  request.candidates = {candidate};
  CandidatePoolBuildResult result = build_candidate_pool_snapshot(request);
  const CandidatePoolSnapshot & goal_snapshot = require_snapshot(
    result, CandidatePoolBuildStatus::VALID, "valid goal");
  require(same_point(goal_snapshot.candidates()[0].candidate.representative_position, {4.0, 4.0}),
    "valid goal_point was not preferred");
  require(goal_snapshot.candidates()[0].candidate.position_source ==
    RepresentativePositionSource::GOAL_POINT, "goal source label differs");

  request.candidates[0].goal_point.reset();
  result = build_candidate_pool_snapshot(request);
  const CandidatePoolSnapshot & missing_goal = require_snapshot(
    result, CandidatePoolBuildStatus::VALID, "missing goal fallback");
  require(same_point(missing_goal.candidates()[0].candidate.representative_position, {3.0, 3.0}),
    "missing goal did not fall back to center");
  require(missing_goal.candidates()[0].candidate.goal_validation ==
    PositionValidationStatus::MISSING, "missing goal status differs");
  require(missing_goal.candidates()[0].candidate.position_source ==
    RepresentativePositionSource::CENTER_FALLBACK, "missing goal fallback label differs");

  request.candidates[0].goal_point = Point2d{
    std::numeric_limits<double>::quiet_NaN(), 4.0};
  result = build_candidate_pool_snapshot(request);
  const CandidatePoolSnapshot & invalid_goal = require_snapshot(
    result, CandidatePoolBuildStatus::VALID, "invalid goal fallback");
  require(invalid_goal.candidates()[0].candidate.goal_validation ==
    PositionValidationStatus::NON_FINITE, "invalid goal reason was not retained");
  require(std::isnan(invalid_goal.candidates()[0].candidate.source.goal_point->x),
    "raw invalid goal was not retained for diagnosis");
  require(invalid_goal.candidates()[0].candidate.position_source ==
    RepresentativePositionSource::CENTER_FALLBACK, "invalid goal did not safely fall back");

  request.candidates[0].goal_point = Point2d{100.0, 100.0};
  result = build_candidate_pool_snapshot(request);
  const CandidatePoolSnapshot & outside_goal = require_snapshot(
    result, CandidatePoolBuildStatus::VALID, "outside goal fallback");
  require(outside_goal.candidates()[0].candidate.goal_validation ==
    PositionValidationStatus::OUTSIDE_MAP, "outside goal reason differs");

  // Requirements 4-6: reject two bad positions, non-finite coordinates, and out-of-map input.
  request.candidates[0].center_point = {-1.0, 3.0};
  require_rejected(
    build_candidate_pool_snapshot(request), CandidateRejectionReason::INVALID_POSITION,
    "both endpoints invalid");

  request = make_request();
  candidate = make_candidate(0U, {2.0, 2.0});
  candidate.goal_point = Point2d{std::numeric_limits<double>::infinity(), 2.0};
  candidate.center_point = {std::numeric_limits<double>::quiet_NaN(), 2.0};
  request.candidates = {candidate};
  result = build_candidate_pool_snapshot(request);
  require_rejected(result, CandidateRejectionReason::INVALID_POSITION, "non-finite endpoints");
  require(result.snapshot->rejected_candidates()[0].goal_validation ==
    PositionValidationStatus::NON_FINITE, "infinite goal not classified as non-finite");

  candidate = make_candidate(0U, {41.0, 2.0});
  request.candidates = {candidate};
  require_rejected(
    build_candidate_pool_snapshot(request), CandidateRejectionReason::INVALID_POSITION,
    "outside-map endpoints");

  candidate = make_candidate(0U, {2.0, 2.0});
  candidate.centroid.x = std::numeric_limits<double>::quiet_NaN();
  request.candidates = {candidate};
  require_rejected(
    build_candidate_pool_snapshot(request), CandidateRejectionReason::INVALID_CENTROID,
    "non-finite centroid");

  // Requirement 7: the existing rotated GridGeometry transform determines coverage.
  request = make_request();
  request.map_geometry = {10U, 8U, 0.5, {7.0, -3.0}, 0.7};
  request.robot_pose.position = map_local_to_world(request.map_geometry, {1.0, 1.0});
  const Point2d rotated_inside = map_local_to_world(request.map_geometry, {2.0, 2.0});
  const Point2d rotated_outside = map_local_to_world(request.map_geometry, {-0.2, 2.0});
  candidate = make_candidate(0U, rotated_inside, 8, "rotated");
  request.candidates = {candidate};
  result = build_candidate_pool_snapshot(request);
  const CandidatePoolSnapshot & rotated = require_snapshot(
    result, CandidatePoolBuildStatus::VALID, "rotated-map inside point");
  require(same_point(rotated.candidates()[0].candidate.representative_position, rotated_inside),
    "rotated-map representative point changed");
  request.candidates[0].goal_point = rotated_outside;
  request.candidates[0].center_point = rotated_outside;
  require_rejected(
    build_candidate_pool_snapshot(request), CandidateRejectionReason::INVALID_POSITION,
    "rotated-map outside point");

  // Requirements 8-10: validity is not reachability, frame mismatch is explicit, and v0 is frozen.
  request = make_request();
  candidate = make_candidate(17U, {5.0, 5.0}, 4, "frame-check");
  request.candidates = {candidate};
  result = build_candidate_pool_snapshot(request);
  const CandidatePoolSnapshot & navigation = require_snapshot(
    result, CandidatePoolBuildStatus::VALID, "navigation boundary");
  require(navigation.candidates()[0].candidate.navigation_status ==
    NavigationFeasibilityStatus::POSITION_VALID_PATH_NOT_VERIFIED,
    "map coverage was incorrectly promoted to Nav2 reachability");
  require(same_point(navigation.robot_pose().position, request.robot_pose.position),
    "robot node did not use the explicit frozen pose");
  require(!same_point(navigation.robot_pose().position, candidate.centroid),
    "candidate geometry was incorrectly used as the robot position");

  request.candidates[0].source_frame_id = "odom";
  result = build_candidate_pool_snapshot(request);
  require_rejected(result, CandidateRejectionReason::INVALID_POSITION, "frame mismatch");
  require(result.snapshot->rejected_candidates()[0].goal_validation ==
    PositionValidationStatus::FRAME_MISMATCH, "frame mismatch status differs");
  request.candidates[0].source_frame_id = " ";
  result = build_candidate_pool_snapshot(request);
  require_rejected(result, CandidateRejectionReason::INVALID_POSITION, "blank source frame");
  require(result.snapshot->rejected_candidates()[0].goal_validation ==
    PositionValidationStatus::FRAME_UNSPECIFIED, "blank frame status differs");
}

void test_sorting_and_numbering()
{
  // Requirements 11-13: exact public unified functions are used; no motion-time or path input exists.
  CandidatePoolBuildRequest request = make_request();
  CandidateInput candidate = make_candidate(9U, {4.0, 5.0}, 16, "cost-check");
  request.candidates = {candidate};
  CandidatePoolBuildResult result = build_candidate_pool_snapshot(request);
  const CandidatePoolSnapshot & cost_snapshot = require_snapshot(
    result, CandidatePoolBuildStatus::VALID, "unified heuristic cost");
  const double direct = euclidean_distance(request.robot_pose.position, {4.0, 5.0});
  const double expected = transform_path_length(direct, 16.0, request.unified_cost);
  require_near(cost_snapshot.candidates()[0].candidate.robot_distance, direct,
    "robot distance differs from euclidean_distance");
  require_near(cost_snapshot.candidates()[0].candidate.heuristic_start_cost, expected,
    "heuristic differs from transform_path_length");
  request.robot_pose.yaw = -2.5;
  result = build_candidate_pool_snapshot(request);
  require_near(result.snapshot->candidates()[0].candidate.heuristic_start_cost, expected,
    "robot yaw introduced an old MRTSP motion-time term");

  // Requirements 14-17: M handling, empty input, contiguous IDs, and source mapping.
  request = make_request();
  request.max_candidates = 20U;
  request.candidates = {
    make_candidate(21U, {2.0, 3.0}, 2, "c21"),
    make_candidate(7U, {3.0, 3.0}, 3, "c07"),
    make_candidate(44U, {4.0, 3.0}, 4, "c44")};
  result = build_candidate_pool_snapshot(request);
  const CandidatePoolSnapshot & small = require_snapshot(
    result, CandidatePoolBuildStatus::VALID, "M exceeds candidates");
  require(small.candidates().size() == 3U, "M incorrectly padded the candidate pool");
  std::vector<std::size_t> mapped_indices;
  for (std::size_t i = 0U; i < small.candidates().size(); ++i) {
    require(small.candidates()[i].candidate_id == i + 1U, "candidate IDs are not 1..m");
    mapped_indices.push_back(small.candidates()[i].candidate.source.source_index);
  }
  std::sort(mapped_indices.begin(), mapped_indices.end());
  require(mapped_indices == std::vector<std::size_t>({7U, 21U, 44U}),
    "source_index mapping was not preserved");
  request.candidates.clear();
  result = build_candidate_pool_snapshot(request);
  const CandidatePoolSnapshot & empty = require_snapshot(
    result, CandidatePoolBuildStatus::EMPTY, "empty candidate list");
  require(empty.candidates().empty() && empty.relations().empty(),
    "empty input produced candidates or edges");
  require(empty.identity_status() == CandidateIdentityStatus::NO_CANDIDATES,
    "empty identity status differs");

  // Requirements 18 and 20: a stable source ID is the first deterministic tie-break key.
  request = make_request();
  request.robot_pose.position = {10.0, 10.0};
  const CandidateInput z = make_candidate(30U, {11.0, 10.0}, 5, "z-id");
  const CandidateInput a = make_candidate(10U, {9.0, 10.0}, 5, "a-id");
  const CandidateInput m = make_candidate(20U, {10.0, 11.0}, 5, "m-id");
  request.candidates = {z, a, m};
  const auto first = build_candidate_pool_snapshot(request).snapshot;
  request.candidates = {m, z, a};
  const auto second = build_candidate_pool_snapshot(request).snapshot;
  const std::vector<std::string> expected_ids{"a-id", "m-id", "z-id"};
  for (std::size_t i = 0U; i < expected_ids.size(); ++i) {
    require(*first->candidates()[i].candidate.source.source_id == expected_ids[i],
      "stable-ID tie order differs");
    require(*second->candidates()[i].candidate.source.source_id == expected_ids[i],
      "input permutation changed stable-ID order");
  }
  require(first->identity_status() == CandidateIdentityStatus::ALL_SOURCE_IDS_UNIQUE,
    "unique stable IDs were not reported");

  // Requirements 19 and 21: finite geometry keys define repeatable strict ordering without epsilon.
  CandidateInput gx = make_candidate(100U, {11.0, 10.0}, 5);
  CandidateInput gy = make_candidate(101U, {10.0, 11.0}, 5);
  CandidateInput gn = make_candidate(102U, {10.0, 9.0}, 5);
  gx.center_point.x = std::numeric_limits<double>::quiet_NaN();  // goal remains valid.
  std::array<CandidateInput, 3U> geometry_candidates{gx, gy, gn};
  std::array<int, 3U> permutation{0, 1, 2};
  std::vector<std::size_t> baseline;
  do {
    request.candidates = {
      geometry_candidates[static_cast<std::size_t>(permutation[0])],
      geometry_candidates[static_cast<std::size_t>(permutation[1])],
      geometry_candidates[static_cast<std::size_t>(permutation[2])]};
    result = build_candidate_pool_snapshot(request);
    const CandidatePoolSnapshot & snapshot = require_snapshot(
      result, CandidatePoolBuildStatus::VALID, "geometry permutation");
    std::vector<std::size_t> order;
    for (const CandidatePoolEntry & entry : snapshot.candidates()) {
      order.push_back(entry.candidate.source.source_index);
    }
    if (baseline.empty()) {
      baseline = order;
    } else {
      require(order == baseline, "geometry tie-break order changed with input permutation");
    }
  } while (std::next_permutation(permutation.begin(), permutation.end()));
  require(result.snapshot->identity_status() == CandidateIdentityStatus::SOURCE_ID_MISSING,
    "missing source IDs were not reported");

  // Requirement 22: same-position candidates remain distinct.
  request.candidates = {
    make_candidate(1U, {12.0, 12.0}, 5, "same-a"),
    make_candidate(2U, {12.0, 12.0}, 5, "same-b")};
  result = build_candidate_pool_snapshot(request);
  require(result.snapshot->candidates().size() == 2U,
    "same-position candidates were incorrectly merged");

  // Requirement 23: bad parameters/gain/NaN/Inf are rejected explicitly.
  auto require_invalid_config = [](CandidatePoolBuildRequest invalid, const std::string & label) {
      invalid.candidates = {make_candidate(0U, {2.0, 2.0}, 5, "valid")};
      const CandidatePoolBuildResult invalid_result = build_candidate_pool_snapshot(invalid);
      require(invalid_result.status == CandidatePoolBuildStatus::INVALID_ARGUMENT &&
        !invalid_result.snapshot, label + " was accepted");
    };
  for (std::size_t field = 0U; field < 6U; ++field) {
    CandidatePoolBuildRequest invalid = make_request();
    double * values[]{&invalid.unified_cost.distance_weight, &invalid.unified_cost.sensor_range,
      &invalid.unified_cost.gain_exponent, &invalid.unified_cost.start_tolerance,
      &invalid.unified_cost.goal_tolerance, &invalid.unified_cost.epsilon};
    *values[field] = -1.0;
    require_invalid_config(invalid, "negative unified-cost field");
    invalid = make_request();
    double * nan_values[]{&invalid.unified_cost.distance_weight, &invalid.unified_cost.sensor_range,
      &invalid.unified_cost.gain_exponent, &invalid.unified_cost.start_tolerance,
      &invalid.unified_cost.goal_tolerance, &invalid.unified_cost.epsilon};
    *nan_values[field] = std::numeric_limits<double>::quiet_NaN();
    require_invalid_config(invalid, "NaN unified-cost field");
  }
  CandidatePoolBuildRequest invalid = make_request();
  invalid.unified_cost.distance_weight = std::numeric_limits<double>::infinity();
  require_invalid_config(invalid, "infinite distance weight");
  invalid = make_request();
  invalid.unified_cost.distance_weight = std::numeric_limits<double>::max();
  invalid.candidates = {make_candidate(0U, {39.0, 39.0}, 1, "overflow-score")};
  require_rejected(
    build_candidate_pool_snapshot(invalid),
    CandidateRejectionReason::NON_FINITE_HEURISTIC_COST,
    "non-finite transformed score");
  invalid = make_request();
  invalid.unified_cost.endpoint_policy = static_cast<EndpointPolicy>(999);
  require_invalid_config(invalid, "unknown endpoint policy");
  invalid = make_request();
  invalid.candidates = {make_candidate(0U, {2.0, 2.0}, 0, "zero-gain")};
  require_rejected(
    build_candidate_pool_snapshot(invalid), CandidateRejectionReason::INVALID_INFORMATION_GAIN,
    "zero information gain");
  invalid.candidates[0].frontier_size = -4;
  require_rejected(
    build_candidate_pool_snapshot(invalid), CandidateRejectionReason::INVALID_INFORMATION_GAIN,
    "negative information gain");
  invalid = make_request();
  invalid.candidates = {make_candidate(0U, {2.0, 2.0}, 5, " ")};
  require_rejected(
    build_candidate_pool_snapshot(invalid), CandidateRejectionReason::INVALID_SOURCE_ID,
    "blank explicit source ID");

  // Requirement 24: zero transformed cost is valid.
  request = make_request();
  request.unified_cost.sensor_range = 100.0;
  request.candidates = {make_candidate(0U, {30.0, 30.0}, 1, "zero-cost")};
  result = build_candidate_pool_snapshot(request);
  require_snapshot(result, CandidatePoolBuildStatus::VALID, "zero transformed cost");
  require(result.snapshot->candidates()[0].candidate.heuristic_start_cost == 0.0,
    "legal zero cost was rejected or changed");
}

void test_relations_and_immutability()
{
  // Requirements 25-32: v0, m^2 directed graph, no loops/returns, traceable frozen endpoints.
  CandidatePoolBuildRequest request = make_request();
  request.max_candidates = 12U;
  for (std::size_t i = 0U; i < 12U; ++i) {
    request.candidates.push_back(make_candidate(
      100U + i, {3.0 + static_cast<double>(i), 5.0 + static_cast<double>(i % 3U)},
      static_cast<std::int64_t>(i + 1U), "frontier-" + std::to_string(i)));
  }
  const CandidatePoolBuildResult result = build_candidate_pool_snapshot(request);
  const CandidatePoolSnapshot & snapshot = require_snapshot(
    result, CandidatePoolBuildStatus::VALID, "12-candidate relation graph");
  require(snapshot.candidates().size() == 12U, "12-candidate pool size differs");
  require(snapshot.relations().size() == 144U, "m=12 did not produce 144 relations");

  std::size_t robot_edges = 0U;
  for (const DirectedAccessRelation & relation : snapshot.relations()) {
    require(relation.source_node_id != relation.target_node_id, "self-loop was generated");
    require(relation.target_node_id != 0U, "return-to-robot relation was generated");
    require(relation.candidate_pool_snapshot_id == request.candidate_pool_snapshot_id,
      "relation snapshot ID differs");
    require(relation.parameter_version == request.parameter_version,
      "relation parameter version differs");
    if (relation.source_node_id == 0U) {
      ++robot_edges;
      require(!relation.source_candidate, "v0 relation has a source candidate trace");
      require(same_point(relation.source_position, snapshot.robot_pose().position),
        "first-hop source is not the frozen robot position");
    } else {
      require(relation.source_candidate.has_value(), "candidate edge lacks source trace");
      const CandidatePoolEntry & source = snapshot.candidates()[relation.source_node_id - 1U];
      require(same_point(relation.source_position, source.candidate.representative_position),
        "candidate source endpoint differs from the pool");
      require(relation.source_candidate->candidate_id == source.candidate_id &&
        relation.source_candidate->source_index == source.candidate.source.source_index,
        "source trace differs from the pool mapping");
    }
    const CandidatePoolEntry & target = snapshot.candidates()[relation.target_node_id - 1U];
    require(same_point(relation.target_position, target.candidate.representative_position),
      "target endpoint differs from the pool");
    require(relation.target_candidate.candidate_id == target.candidate_id &&
      relation.target_candidate.source_index == target.candidate.source.source_index,
      "target trace differs from the pool mapping");
  }
  require(robot_edges == 12U, "robot-to-candidate relation count differs");

  const DirectedAccessRelation & forward = find_relation(snapshot, 1U, 2U);
  const DirectedAccessRelation & reverse = find_relation(snapshot, 2U, 1U);
  require(same_point(forward.source_position, reverse.target_position) &&
    same_point(forward.target_position, reverse.source_position),
    "forward/reverse directed endpoints differ");

  // Requirements 33-35 and 40: deep copies survive caller mutation; only const access is exposed.
  CandidatePoolBuildRequest mutable_request = make_request();
  mutable_request.candidates = {
    make_candidate(1U, {5.0, 6.0}, 3, "immutable-a"),
    make_candidate(2U, {7.0, 8.0}, 4, "immutable-b")};
  const auto immutable = build_candidate_pool_snapshot(mutable_request).snapshot;
  require(immutable != nullptr, "immutable snapshot build failed");
  const Point2d saved_robot = immutable->robot_pose().position;
  const Point2d saved_candidate = immutable->candidates()[0].candidate.representative_position;
  const double saved_weight = immutable->unified_cost().distance_weight;
  const std::string saved_source = *immutable->candidates()[0].candidate.source.source_id;
  mutable_request.robot_pose.position = {30.0, 30.0};
  mutable_request.candidates[0].goal_point = Point2d{31.0, 31.0};
  mutable_request.candidates[0].source_id = "mutated";
  mutable_request.unified_cost.distance_weight = 99.0;
  mutable_request.map_association.frame_id = "mutated";
  require(same_point(immutable->robot_pose().position, saved_robot),
    "caller robot mutation changed an old snapshot");
  require(same_point(immutable->candidates()[0].candidate.representative_position, saved_candidate),
    "caller candidate mutation changed an old snapshot");
  require(immutable->unified_cost().distance_weight == saved_weight,
    "caller parameter mutation changed an old snapshot");
  require(*immutable->candidates()[0].candidate.source.source_id == saved_source,
    "caller source mutation changed an old snapshot");
  require(immutable->heading_policy_status() == PlanningHeadingPolicyStatus::NOT_DETERMINED,
    "B3 heading policy was incorrectly claimed as determined");
}

void test_source_contract_states()
{
  // Requirements 36-38: verified map/version evidence is copied; absent evidence stays explicit.
  CandidatePoolBuildRequest request = make_request();
  request.batch_metadata.source_version = complete_source_version();
  CandidateInput candidate = make_candidate(0U, {3.0, 3.0}, 5, "versioned");
  candidate.source_version = request.batch_metadata.source_version;
  request.candidates = {candidate};
  request.map_association.status = SourceAssociationStatus::VERIFIED;
  request.map_association.map_snapshot_id = 900U;
  request.map_association.occupancy_content_version = 901U;
  request.map_association.cost_content_version = 902U;
  request.map_association.epoch = 903U;
  request.map_association.frame_id = "map";
  request.map_association.verification_evidence = "explicit synthetic content-version link";
  CandidatePoolBuildResult result = build_candidate_pool_snapshot(request);
  const CandidatePoolSnapshot & verified = require_snapshot(
    result, CandidatePoolBuildStatus::VALID, "verified map association");
  require(verified.map_association().status == SourceAssociationStatus::VERIFIED &&
    verified.map_association().map_snapshot_id == 900U &&
    verified.map_association().occupancy_content_version == 901U &&
    verified.map_association().cost_content_version == 902U &&
    verified.map_association().epoch == 903U,
    "map association versions were not preserved");
  require(verified.source_consistency_status() ==
    CandidateSourceConsistencyStatus::PRESENT_AND_CONSISTENT,
    "complete consistent source versions were not reported");

  request = make_request();
  request.candidates = {make_candidate(0U, {3.0, 3.0}, 5, "unverified")};
  result = build_candidate_pool_snapshot(request);
  const CandidatePoolSnapshot & unverified = require_snapshot(
    result, CandidatePoolBuildStatus::VALID, "unverified source association");
  require(unverified.map_association().status == SourceAssociationStatus::NOT_VERIFIED,
    "unverified map source was promoted to verified");
  require(unverified.source_consistency_status() ==
    CandidateSourceConsistencyStatus::VERSION_METADATA_MISSING,
    "missing candidate versions lack an explicit state");

  request.map_association.status = SourceAssociationStatus::VERIFIED;
  result = build_candidate_pool_snapshot(request);
  require(result.status == CandidatePoolBuildStatus::INVALID_ARGUMENT && !result.snapshot,
    "incomplete VERIFIED map association was accepted");

  request = make_request();
  request.candidates = {make_candidate(0U, {3.0, 3.0}, 5, "mismatch")};
  request.map_association.status = SourceAssociationStatus::MISMATCH;
  request.map_association.verification_evidence = "candidate map generation differs";
  result = build_candidate_pool_snapshot(request);
  const CandidatePoolSnapshot & mismatch = require_snapshot(
    result, CandidatePoolBuildStatus::SOURCE_ASSOCIATION_MISMATCH, "map mismatch");
  require(mismatch.map_association().status == SourceAssociationStatus::MISMATCH,
    "map mismatch status was lost");

  request = make_request();
  request.batch_metadata.source_version = complete_source_version(100U);
  candidate = make_candidate(0U, {3.0, 3.0}, 5, "conflict");
  candidate.source_version = complete_source_version(100U);
  candidate.source_version.map_generation = 999U;
  request.candidates = {candidate};
  result = build_candidate_pool_snapshot(request);
  require(result.status == CandidatePoolBuildStatus::INCONSISTENT_SOURCE_METADATA &&
    !result.snapshot, "conflicting source versions were accepted");

  request = make_request();
  request.batch_metadata.source_version = {};
  CandidateInput first = make_candidate(0U, {3.0, 3.0}, 5, "pair-missing");
  CandidateInput second = make_candidate(1U, {4.0, 4.0}, 5, "pair-conflict-a");
  CandidateInput third = make_candidate(2U, {5.0, 5.0}, 5, "pair-conflict-b");
  second.source_version.map_generation = 7U;
  third.source_version.map_generation = 8U;
  request.candidates = {first, second, third};
  result = build_candidate_pool_snapshot(request);
  require(result.status == CandidatePoolBuildStatus::INCONSISTENT_SOURCE_METADATA &&
    !result.snapshot,
    "candidate-to-candidate generation conflict was hidden by missing batch metadata");

  // Requirement 39 plus suppression/source-mode contracts.
  request = make_request();
  request.batch_metadata.processing_mode = CandidateProcessingMode::ESCAPE;
  result = build_candidate_pool_snapshot(request);
  require(result.status == CandidatePoolBuildStatus::ESCAPE_MODE_REJECTED && !result.snapshot,
    "escape input silently entered the normal pool");
  request = make_request();
  request.batch_metadata.suppression_status = SuppressionFilterStatus::NOT_VERIFIED;
  result = build_candidate_pool_snapshot(request);
  require(result.status == CandidatePoolBuildStatus::SUPPRESSION_NOT_VERIFIED && !result.snapshot,
    "unknown suppression state entered the normal pool");
  request = make_request();
  candidate = make_candidate(0U, {3.0, 3.0}, 5, "metadata-mismatch");
  candidate.source_kind = CandidateSourceKind::FRONTIER_EXPLORER;
  request.candidates = {candidate};
  result = build_candidate_pool_snapshot(request);
  require(result.status == CandidatePoolBuildStatus::INCONSISTENT_SOURCE_METADATA &&
    !result.snapshot, "candidate/batch source mismatch was accepted");
  request.candidates = {
    make_candidate(0U, {3.0, 3.0}, 5, "duplicate-index-a"),
    make_candidate(0U, {4.0, 4.0}, 5, "duplicate-index-b")};
  request.candidates[1].source_kind = CandidateSourceKind::SYNTHETIC;
  result = build_candidate_pool_snapshot(request);
  require(result.status == CandidatePoolBuildStatus::INCONSISTENT_SOURCE_METADATA,
    "duplicate source_index was accepted");

  request = make_request();
  request.candidates = {
    make_candidate(0U, {3.0, 3.0}, 5, "duplicate-id"),
    make_candidate(1U, {4.0, 4.0}, 5, "duplicate-id")};
  result = build_candidate_pool_snapshot(request);
  require(result.snapshot->identity_status() == CandidateIdentityStatus::SOURCE_ID_DUPLICATED,
    "duplicate source IDs were not reported");
}

struct ReferenceCandidate
{
  std::size_t source_index{};
  std::string source_id;
  Point2d position;
  std::int64_t gain{};
  double cost{};
};

double independent_cost(
  const Point2d & robot, const Point2d & candidate, std::int64_t gain,
  const UnifiedCostConfig & config)
{
  const double dx = candidate.x - robot.x;
  const double dy = candidate.y - robot.y;
  const double distance = std::sqrt(dx * dx + dy * dy);
  const double adjusted = std::max(0.0, distance - config.sensor_range);
  const double denominator = std::pow(
    std::max(1.0, static_cast<double>(gain)), config.gain_exponent);
  return config.distance_weight * adjusted / denominator;
}

void test_random_reference()
{
  std::mt19937_64 rng(0xB221C0DEULL);
  std::uniform_int_distribution<int> count_distribution(1, 20);
  std::uniform_int_distribution<int> max_distribution(1, 16);
  std::uniform_int_distribution<int> gain_distribution(1, 80);
  std::uniform_real_distribution<double> coordinate_distribution(1.0, 99.0);
  std::uniform_real_distribution<double> weight_distribution(0.0, 4.0);
  std::uniform_real_distribution<double> sensor_distribution(0.0, 15.0);
  std::uniform_real_distribution<double> exponent_distribution(0.0, 2.0);
  constexpr std::size_t kRandomCases = 1000U;

  for (std::size_t trial = 0U; trial < kRandomCases; ++trial) {
    CandidatePoolBuildRequest request = make_request();
    request.candidate_pool_snapshot_id = 100000U + trial;
    request.map_geometry = {100U, 100U, 1.0, {0.0, 0.0}, 0.0};
    request.robot_pose.position = {50.0, 50.0};
    request.max_candidates = static_cast<std::size_t>(max_distribution(rng));
    request.unified_cost.distance_weight = weight_distribution(rng);
    request.unified_cost.sensor_range = sensor_distribution(rng);
    request.unified_cost.gain_exponent = exponent_distribution(rng);

    const int count = count_distribution(rng);
    std::vector<ReferenceCandidate> reference;
    reference.reserve(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) {
      ReferenceCandidate value;
      value.source_index = static_cast<std::size_t>(i * 3 + 1);
      value.source_id = "trial-" + std::to_string(trial) + "-id-" + std::to_string(i);
      value.position = {coordinate_distribution(rng), coordinate_distribution(rng)};
      value.gain = gain_distribution(rng);
      value.cost = independent_cost(
        request.robot_pose.position, value.position, value.gain, request.unified_cost);
      reference.push_back(value);
      request.candidates.push_back(make_candidate(
        value.source_index, value.position, value.gain, value.source_id));
    }
    std::shuffle(request.candidates.begin(), request.candidates.end(), rng);
    std::sort(reference.begin(), reference.end(), [](const auto & lhs, const auto & rhs) {
      if (lhs.cost != rhs.cost) {
        return lhs.cost < rhs.cost;
      }
      return lhs.source_id < rhs.source_id;
    });
    reference.resize(std::min(request.max_candidates, reference.size()));

    const CandidatePoolBuildResult result = build_candidate_pool_snapshot(request);
    const CandidatePoolSnapshot & snapshot = require_snapshot(
      result, CandidatePoolBuildStatus::VALID,
      "random reference case " + std::to_string(trial));
    require(snapshot.candidates().size() == reference.size(),
      "random top-M count differs at trial " + std::to_string(trial));
    for (std::size_t i = 0U; i < reference.size(); ++i) {
      const CandidatePoolEntry & actual = snapshot.candidates()[i];
      require(actual.candidate_id == i + 1U,
        "random candidate ID differs at trial " + std::to_string(trial));
      require(actual.candidate.source.source_index == reference[i].source_index &&
        *actual.candidate.source.source_id == reference[i].source_id,
        "random source mapping/order differs at trial " + std::to_string(trial));
      require(same_point(actual.candidate.representative_position, reference[i].position),
        "random representative endpoint differs at trial " + std::to_string(trial));
      require_near(actual.candidate.heuristic_start_cost, reference[i].cost,
        "random independent cost differs at trial " + std::to_string(trial));
    }

    const std::size_t m = reference.size();
    require(snapshot.relations().size() == m * m,
      "random relation count differs at trial " + std::to_string(trial));
    for (const DirectedAccessRelation & relation : snapshot.relations()) {
      require(relation.source_node_id != relation.target_node_id &&
        relation.target_node_id > 0U && relation.target_node_id <= m,
        "random graph contains an invalid edge at trial " + std::to_string(trial));
      const CandidatePoolEntry & target = snapshot.candidates()[relation.target_node_id - 1U];
      require(same_point(relation.target_position, target.candidate.representative_position) &&
        relation.target_candidate.source_index == target.candidate.source.source_index,
        "random target trace differs at trial " + std::to_string(trial));
      if (relation.source_node_id == 0U) {
        require(same_point(relation.source_position, snapshot.robot_pose().position),
          "random first-hop endpoint differs at trial " + std::to_string(trial));
      } else {
        const CandidatePoolEntry & source = snapshot.candidates()[relation.source_node_id - 1U];
        require(same_point(relation.source_position, source.candidate.representative_position),
          "random source endpoint differs at trial " + std::to_string(trial));
      }
    }
  }
}

}  // namespace

int main()
{
  try {
    test_normalization_and_validation();
    test_sorting_and_numbering();
    test_relations_and_immutability();
    test_source_contract_states();
    test_random_reference();
  } catch (const std::exception & error) {
    std::cerr << "test_tag_ch2_candidate_contract: " << error.what() << '\n';
    return 1;
  }
  std::cout << "test_tag_ch2_candidate_contract: PASS (40 deterministic requirements, "
            << "1000 randomized reference cases)\n";
  return 0;
}
