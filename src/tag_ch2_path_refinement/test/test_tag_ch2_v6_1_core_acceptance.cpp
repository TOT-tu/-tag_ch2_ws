#include "tag_ch2_path_refinement/tag_ch2_full_plancost.hpp"
#include "tag_ch2_path_refinement/tag_ch2_decision_cycle.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <iostream>
#include <limits>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

namespace
{
using namespace tag_ch2;

FullPlancostInput make_input(
  std::size_t m, std::uint64_t batch_id = 1U, std::uint64_t epoch = 1U,
  RollingGeometry geom = {100U, 100U, 0.05, 0.0, 0.0, 0.0, "map"},
  double y_offset = 0.0)
{
  FullPlancostInput in;
  in.session_id = "v6_1_session";
  in.batch_id = batch_id;
  in.decision_id = batch_id * 10U;
  in.snapshot_id = batch_id * 100U;
  in.source_revision = "rev-v6-1";
  in.frame_id = geom.frame_id;
  in.epoch = epoch;
  in.geometry = geom;
  in.robot_position = {0.0, 0.0};
  in.robot_heading_rad = 0.0;
  in.robot_heading_valid = true;
  for (std::size_t i = 0; i < m; ++i) {
    in.candidates.push_back({10U + i, {1.0 + static_cast<double>(i), y_offset}});
  }
  return in;
}

FullPlancostRelationResult ok_rel(
  std::size_t s, std::size_t t, const FullPlancostInput & in, double length)
{
  FullPlancostRelationResult r;
  r.status = FullPlancostRelationStatus::PLANNED;
  r.query_id = 1000U + s * 10U + t;
  r.source_node = s;
  r.target_node = t;
  r.session_id = in.session_id;
  r.batch_id = in.batch_id;
  r.frame_id = in.frame_id;
  r.epoch = in.epoch;
  r.path_length_m = length;
  r.action_submitted = true;
  r.action_terminal_confirmed = true;
  r.cleanup_confirmed = true;
  r.identity_verified = true;
  r.verified_start = (s == 0U) ? in.robot_position : in.candidates[s - 1U].position;
  r.verified_goal = in.candidates[t - 1U].position;
  return r;
}

CandidatePoolSnapshot make_pool(
  const std::vector<Point2d> & pts, const std::string & frame = "map",
  std::size_t width = 100U, std::size_t height = 100U, std::uint64_t batch = 1U)
{
  CandidatePoolBuildRequest req;
  req.candidate_pool_snapshot_id = 50U;
  req.map_geometry = {width, height, 0.05, {0.0, 0.0}, 0.0};
  req.map_frame_id = frame;
  req.robot_pose = {{0.0, 0.0}, 0.0, frame, 10, "test", 1U};
  req.batch_metadata.source_kind = CandidateSourceKind::SYNTHETIC;
  req.batch_metadata.source_label = "synthetic";
  req.batch_metadata.schema_version = 1U;
  req.batch_metadata.source_revision = "rev-v6-1";
  req.batch_metadata.session_id = "v6_1_session";
  req.batch_metadata.batch_id = batch;
  req.batch_metadata.parameter_fingerprint = 7U;
  req.batch_metadata.processing_mode = CandidateProcessingMode::NORMAL;
  req.batch_metadata.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
  req.max_candidates = pts.size();
  req.parameter_version = 9U;
  req.unified_cost = {1.0, 0.0, 1.0, EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED,
    0.0, 0.0, 1.0e-9};
  req.map_association.status = SourceAssociationStatus::NOT_VERIFIED;
  for (std::size_t i = 0; i < pts.size(); ++i) {
    CandidateInput c;
    c.source_index = i;
    c.source_id = "cand_" + std::to_string(i);
    c.centroid = pts[i];
    c.center_point = pts[i];
    c.goal_point = pts[i];
    c.frontier_size = 10;
    c.source_frame_id = frame;
    c.source_kind = CandidateSourceKind::SYNTHETIC;
    c.processing_mode = CandidateProcessingMode::NORMAL;
    c.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
    req.candidates.push_back(c);
  }
  const auto built = build_candidate_pool_snapshot(req);
  assert(built.status == CandidatePoolBuildStatus::VALID && built.snapshot);
  return *built.snapshot;
}

FrozenSourceIdentity make_identity(std::uint64_t batch = 1U, std::uint64_t epoch = 1U)
{
  FrozenSourceIdentity id;
  id.run_id = 1U;
  id.decision_id = batch * 10U;
  id.freeze_id = batch * 100U;
  id.joint_snapshot_id = 2U;
  id.candidate_pool_snapshot_id = 50U;
  id.map_snapshot_id = 3U;
  id.map_epoch = epoch;
  id.occupancy_content_version = 4U;
  id.cost_content_version = 5U;
  id.candidate_session_id = "v6_1_session";
  id.candidate_batch_id = batch;
  id.source_revision = "rev-v6-1";
  id.explorer_parameter_fingerprint = 7U;
  id.local_parameter_version = 9U;
  id.planner = {"/compute_path_to_pose", "GridBased", true, "cfg", "test", 1U};
  return id;
}

void run_a_group()
{
  RollingGeometry base{100U, 100U, 0.05, 0.0, 0.0, 0.0, "map"};
  auto base_validity = [&]() {
      RollingDecisionValidity v;
      v.frozen_geometry = base;
      v.current_geometry = base;
      v.frozen_occupancy_geometry = base;
      v.current_occupancy_geometry = base;
      v.frozen_cost_geometry = base;
      v.current_cost_geometry = base;
      v.frozen_occupancy_content_version = 10U;
      v.current_occupancy_content_version = 10U;
      v.frozen_cost_content_version = 20U;
      v.current_cost_content_version = 20U;
      return v;
    };

  // A01: No change
  assert(base_validity().classify() == RollingMapChange::NO_CHANGE);
  // A02: Raw costmap content update
  {
    auto v = base_validity();
    v.current_cost_content_version = 21U;
    assert(v.classify() == RollingMapChange::CONTENT_UPDATED);
  }
  // A03: Occupancy content update
  {
    auto v = base_validity();
    v.current_occupancy_content_version = 11U;
    assert(v.classify() == RollingMapChange::CONTENT_UPDATED);
  }
  // A04: Both content updates
  {
    auto v = base_validity();
    v.current_cost_content_version = 21U;
    v.current_occupancy_content_version = 11U;
    const auto d = v.classify_detail();
    assert(d.classification == RollingMapChange::CONTENT_UPDATED &&
      d.occupancy_content_changed && d.cost_content_changed);
  }
  // A05-A10: Geometry changes (cost width, cost height, occ size, resolution, origin xy, origin yaw)
  {
    auto v = base_validity();
    v.current_cost_geometry->width = 105U;
    assert(v.classify() == RollingMapChange::GEOMETRY_REBUILD_REQUIRED);
  }
  {
    auto v = base_validity();
    v.current_cost_geometry->height = 105U;
    assert(v.classify() == RollingMapChange::GEOMETRY_REBUILD_REQUIRED);
  }
  {
    auto v = base_validity();
    v.current_occupancy_geometry->width = 120U;
    v.current_occupancy_geometry->height = 120U;
    assert(v.classify() == RollingMapChange::GEOMETRY_REBUILD_REQUIRED);
  }
  {
    auto v = base_validity();
    v.current_cost_geometry->resolution = 0.10;
    assert(v.classify() == RollingMapChange::GEOMETRY_REBUILD_REQUIRED);
  }
  {
    auto v = base_validity();
    v.current_cost_geometry->origin_x = -1.0;
    v.current_cost_geometry->origin_y = 0.5;
    assert(v.classify() == RollingMapChange::GEOMETRY_REBUILD_REQUIRED);
  }
  {
    auto v = base_validity();
    v.current_cost_geometry->origin_yaw = 0.25;
    assert(v.classify() == RollingMapChange::GEOMETRY_REBUILD_REQUIRED);
  }
  // A11: Frame incompatible (not misclassified as geometry rebuild)
  {
    auto v = base_validity();
    v.current_cost_geometry->frame_id = "odom";
    const auto d = v.classify_detail();
    assert(d.classification == RollingMapChange::FRAME_OR_EPOCH_INVALID &&
      d.frame_mismatch && !d.cost_geometry_changed);
    const auto in = make_input(2U);
    FullPlancostConfig cfg;
    cfg.planning_horizon = 2U;
    const auto res = run_full_plancost(in, cfg,
      [](std::size_t s, std::size_t t, const FullPlancostInput & cur) {
        return ok_rel(s, t, cur, 2.0);
      },
      [&]() {return v;});
    assert(res.status == FullPlancostDecisionStatus::SAFETY_BLOCKED);
  }
  // A12: Epoch change
  {
    auto v = base_validity();
    v.epoch_matches = false;
    assert(v.classify() == RollingMapChange::FRAME_OR_EPOCH_INVALID);
    const auto in = make_input(2U);
    FullPlancostConfig cfg;
    cfg.planning_horizon = 2U;
    const auto res = run_full_plancost(in, cfg,
      [](std::size_t s, std::size_t t, const FullPlancostInput & cur) {
        return ok_rel(s, t, cur, 2.0);
      },
      [&]() {return v;});
    assert(res.status == FullPlancostDecisionStatus::MAP_REBUILD_REQUIRED);
  }
  // A13: Source missing
  {
    auto v = base_validity();
    v.source_present = false;
    assert(v.classify() == RollingMapChange::SOURCE_INVALID);
    const auto in = make_input(2U);
    FullPlancostConfig cfg;
    cfg.planning_horizon = 2U;
    const auto res = run_full_plancost(in, cfg,
      [](std::size_t s, std::size_t t, const FullPlancostInput & cur) {
        return ok_rel(s, t, cur, 2.0);
      },
      [&]() {return v;});
    assert(res.status == FullPlancostDecisionStatus::SAFETY_BLOCKED);
  }
  // A14: Geometry + content simultaneously
  {
    auto v = base_validity();
    v.current_cost_geometry->width = 110U;
    v.current_cost_content_version = 25U;
    const auto d = v.classify_detail();
    assert(d.classification == RollingMapChange::GEOMETRY_REBUILD_REQUIRED &&
      d.cost_geometry_changed && d.cost_content_changed);
  }
  // A15: Geometry + epoch simultaneously
  {
    auto v = base_validity();
    v.current_occupancy_geometry->height = 110U;
    v.epoch_matches = false;
    const auto d = v.classify_detail();
    assert(d.classification == RollingMapChange::FRAME_OR_EPOCH_INVALID &&
      d.occupancy_geometry_changed && d.epoch_mismatch);
  }
  // A16: Geometry changes during the very last (16th) planner query -> cannot output old target
  {
    const auto in = make_input(4U);
    FullPlancostConfig cfg;
    cfg.planning_horizon = 4U;
    std::size_t query_calls = 0U;
    bool geom_changed = false;
    const auto res = run_full_plancost(in, cfg,
      [&](std::size_t s, std::size_t t, const FullPlancostInput & cur) {
        ++query_calls;
        if (query_calls == 16U) {geom_changed = true;}
        return ok_rel(s, t, cur, 2.0);
      },
      [&]() {
        auto v = base_validity();
        if (geom_changed) {v.current_cost_geometry->width = 120U;}
        return v;
      },
      {},
      []() {return true;});
    assert(query_calls == 16U);
    assert(res.status == FullPlancostDecisionStatus::MAP_REBUILD_REQUIRED);
    assert(res.selected_first == 0U && res.selected_sequence.empty());
  }
}

void run_b_group()
{
  // B01-B04: M=1..4 exact M^2 distinct directed relations, no self-loops
  for (std::size_t m : {1U, 2U, 3U, 4U}) {
    const auto in = make_input(m);
    FullPlancostConfig cfg;
    cfg.planning_horizon = 8U;
    std::vector<std::pair<std::size_t, std::size_t>> seen;
    const auto res = run_full_plancost(in, cfg,
      [&](std::size_t s, std::size_t t, const FullPlancostInput & cur) {
        seen.emplace_back(s, t);
        return ok_rel(s, t, cur, 1.5 + 0.1 * static_cast<double>(s + t));
      });
    assert(res.status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(res.expected_relation_count == m * m);
    assert(res.actually_submitted_query_count == m * m);
    assert(res.relation_results.size() == m * m);
    assert(res.effective_horizon == std::min<std::size_t>(8U, m));
    auto unique_seen = seen;
    std::sort(unique_seen.begin(), unique_seen.end());
    unique_seen.erase(std::unique(unique_seen.begin(), unique_seen.end()), unique_seen.end());
    assert(unique_seen.size() == m * m);
    for (const auto & e : unique_seen) {
      assert(e.first != e.second);
      assert(e.second >= 1U && e.second <= m);
      assert(e.first <= m);
    }
  }

  // B05-B08: Geometry change after 1, 8, 11, 15 queries
  for (std::size_t trigger_after : {1U, 8U, 11U, 15U}) {
    const auto initial = make_input(4U, 1U);
    const auto rebuilt = make_input(4U, 2U, 1U, {120U, 120U, 0.05, 0.0, 0.0, 0.0, "map"});
    FullPlancostConfig cfg;
    cfg.planning_horizon = 8U;
    std::size_t submitted_count = 0U;
    bool geom_dirty = false;
    bool rebuilt_done = false;
    const auto res = run_full_plancost(initial, cfg,
      [&](std::size_t s, std::size_t t, const FullPlancostInput & cur) {
        ++submitted_count;
        if (!rebuilt_done && submitted_count == trigger_after) {geom_dirty = true;}
        return ok_rel(s, t, cur, 2.0 + 0.2 * static_cast<double>(t));
      },
      [&]() {
        RollingDecisionValidity v;
        v.frozen_geometry = initial.geometry;
        v.current_geometry = geom_dirty ? rebuilt.geometry : initial.geometry;
        return v;
      },
      [&]() -> std::optional<FullPlancostInput> {
        geom_dirty = false;
        rebuilt_done = true;
        return rebuilt;
      },
      []() {return true;});
    assert(res.status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(res.geometry_rebuild_count == 1U);
    assert(res.discarded_query_count == trigger_after);
    assert(res.actually_submitted_query_count == trigger_after + 16U);
    assert(res.relation_results.size() == 16U);
    assert(res.final_batch_id == 2U);
    for (const auto & rr : res.relation_results) {
      assert(rr.batch_id == 2U);
    }
    if (trigger_after == 11U) {
      // B07 explicit assertion: 11 old + 16 new = 27
      assert(submitted_count == 27U);
      assert(res.actually_submitted_query_count == 27U);
    }
  }

  // B09-B11: 4->3, 3->4, 4->1 candidate rebuilds + K_eff recomputation
  auto check_rebuild_m = [](std::size_t m1, std::size_t m2) {
      const auto initial = make_input(m1, 10U);
      const auto rebuilt = make_input(m2, 11U, 1U, {120U, 100U, 0.05, 0.0, 0.0, 0.0, "map"});
      FullPlancostConfig cfg;
      cfg.planning_horizon = 8U;
      bool dirty = true;
      const auto res = run_full_plancost(initial, cfg,
        [](std::size_t s, std::size_t t, const FullPlancostInput & cur) {
          return ok_rel(s, t, cur, 2.0);
        },
        [&]() {
          RollingDecisionValidity v;
          v.frozen_geometry = initial.geometry;
          v.current_geometry = dirty ? rebuilt.geometry : initial.geometry;
          return v;
        },
        [&]() -> std::optional<FullPlancostInput> {
          dirty = false;
          return rebuilt;
        },
        []() {return true;});
      assert(res.status == FullPlancostDecisionStatus::DECISION_SELECTED);
      assert(res.candidate_count == m2);
      assert(res.expected_relation_count == m2 * m2);
      assert(res.relation_results.size() == m2 * m2);
      assert(res.effective_horizon == std::min<std::size_t>(8U, m2));
      assert(res.selected_sequence.size() == std::min<std::size_t>(8U, m2));
    };
  check_rebuild_m(4U, 3U);
  check_rebuild_m(3U, 4U);
  check_rebuild_m(4U, 1U);

  // B12: 2 -> 4 via run_full_plancost_rolling_decision (configured_K=8 preserved across decisions)
  {
    const auto t0 = std::chrono::steady_clock::now();
    DecisionCycleConfig cfg;
    cfg.horizon = 8U;
    cfg.query_budget = 3U;  // B18: must NOT truncate M^2
    cfg.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
    cfg.full_plancost_rolling_decision = true;

    const auto enqueue_full_ok = [t0](SyntheticDecisionOracle & o, const FrozenSourceIdentity & id,
      std::size_t m)
    {
      std::vector<Edge> edges;
      for (std::size_t t = 1U; t <= m; ++t) {edges.push_back({0U, t});}
      for (std::size_t s = 1U; s <= m; ++s) {
        for (std::size_t t = 1U; t <= m; ++t) {
          if (s != t) {edges.push_back({s, t});}
        }
      }
      for (std::size_t i = 0U; i < edges.size(); ++i) {
        OracleQueryResponse r;
        r.state = OracleQueryState::COMPLETED;
        r.query_submitted = true;
        r.query_finished = true;
        r.original_b3_status = OracleB3Status::SUCCESS;
        r.admission_kind = AdmissionKind::B3_CURRENT;
        r.contract_valid = true;
        r.identity_verified = true;
        r.source_identity = id;
        r.query_id = 100U + i;
        r.verified_edge = edges[i];
        r.verified_session_id = id.candidate_session_id;
        r.verified_batch_id = id.candidate_batch_id;
        r.verified_frame_id = "map";
        r.verified_epoch = id.map_epoch;
        r.physical_path_length_m = 2.0 + static_cast<double>(i);
        r.submitted_at = t0 + std::chrono::milliseconds(10 * static_cast<int>(i + 1));
        r.completed_at = r.submitted_at + std::chrono::milliseconds(5);
        o.enqueue_query(r);
      }
    };

    const auto id1 = make_identity(1U);
    const auto pool2 = make_pool({{1.0, 0.0}, {2.0, 0.0}}, "map", 100U, 100U, 1U);
    SyntheticDecisionOracle o1(t0);
    o1.set_initial_freeze({id1, pool2});
    enqueue_full_ok(o1, id1, 2U);
    const auto res1 = run_full_plancost_rolling_decision(o1, cfg, 1U);
    assert(res1.selection_status == DecisionSelectionStatus::ONLINE_SELECTED);
    assert(res1.effective_horizon == 2U && res1.configured_horizon == 8U);

    const auto id2 = make_identity(2U);
    const auto pool4 = make_pool({{1.0, 0.0}, {2.0, 0.0}, {3.0, 0.0}, {4.0, 0.0}}, "map", 100U, 100U, 2U);
    SyntheticDecisionOracle o2(t0);
    o2.set_initial_freeze({id2, pool4});
    enqueue_full_ok(o2, id2, 4U);
    const auto res2 = run_full_plancost_rolling_decision(o2, cfg, 2U);
    assert(res2.selection_status == DecisionSelectionStatus::ONLINE_SELECTED);
    assert(res2.effective_horizon == 4U && res2.configured_horizon == 8U);
    assert(res2.submitted_q == 16U);  // B18 verified too

    // R05 core negative: submitted query without verified_edge proof is rejected as SAFETY_BLOCKED.
    SyntheticDecisionOracle o_missing_proof(t0);
    o_missing_proof.set_initial_freeze({id1, pool2});
    OracleQueryResponse no_proof;
    no_proof.state = OracleQueryState::COMPLETED;
    no_proof.query_submitted = true;
    no_proof.query_finished = true;
    no_proof.original_b3_status = OracleB3Status::SUCCESS;
    no_proof.admission_kind = AdmissionKind::B3_CURRENT;
    no_proof.contract_valid = true;
    no_proof.identity_verified = true;
    no_proof.source_identity = id1;
    no_proof.physical_path_length_m = 2.0;
    o_missing_proof.enqueue_query(no_proof);
    const auto res_missing = run_full_plancost_rolling_decision(o_missing_proof, cfg, 99U);
    assert(res_missing.full_plancost_status == FullPlancostDecisionStatus::SAFETY_BLOCKED);
    assert(res_missing.selection_status == DecisionSelectionStatus::NO_VALID_DECISION);
    assert(!res_missing.selected_first.has_value());
  }

  // B13 & B14: Candidate count unchanged, order/endpoints changed -> no old costs inherited
  {
    auto initial = make_input(4U, 20U);
    auto reordered = make_input(4U, 21U, 1U, {120U, 100U, 0.05, 0.0, 0.0, 0.0, "map"});
    std::reverse(reordered.candidates.begin(), reordered.candidates.end());
    reordered.candidates[0].position = {10.0, 5.0};
    FullPlancostConfig cfg;
    cfg.planning_horizon = 4U;
    bool dirty = false;
    std::size_t q_count = 0U;
    const auto res = run_full_plancost(initial, cfg,
      [&](std::size_t s, std::size_t t, const FullPlancostInput & cur) {
        ++q_count;
        if (cur.batch_id == 20U && q_count == 3U) {dirty = true;}
        const double len = (cur.batch_id == 20U) ? 100.0 :
          ((t == 1U) ? 50.0 : 1.0);
        return ok_rel(s, t, cur, len);
      },
      [&]() {
        RollingDecisionValidity v;
        v.frozen_geometry = initial.geometry;
        v.current_geometry = dirty ? reordered.geometry : initial.geometry;
        return v;
      },
      [&]() -> std::optional<FullPlancostInput> {
        dirty = false;
        return reordered;
      },
      []() {return true;});
    assert(res.status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(res.selected_first != 1U);  // new costs (50.0 for t=1, 1.0 for others) govern selection
    for (const auto & rr : res.relation_results) {
      assert(rr.path_length_m < 99.0);
    }
  }

  // B15: Discarded matrix contained UNKNOWN before rebuild -> new matrix succeeds cleanly
  {
    const auto initial = make_input(3U, 30U);
    const auto rebuilt = make_input(3U, 31U, 1U, {110U, 100U, 0.05, 0.0, 0.0, 0.0, "map"});
    FullPlancostConfig cfg;
    cfg.planning_horizon = 3U;
    bool dirty = false;
    std::size_t q_count = 0U;
    const auto res = run_full_plancost(initial, cfg,
      [&](std::size_t s, std::size_t t, const FullPlancostInput & cur) {
        ++q_count;
        auto r = ok_rel(s, t, cur, 2.0);
        if (cur.batch_id == 30U && q_count == 1U) {
          r.status = FullPlancostRelationStatus::UNKNOWN;
          r.reason = "TRANSIENT_FAILURE";
        }
        if (cur.batch_id == 30U && q_count == 2U) {dirty = true;}
        return r;
      },
      [&]() {
        RollingDecisionValidity v;
        v.frozen_geometry = initial.geometry;
        v.current_geometry = dirty ? rebuilt.geometry : initial.geometry;
        return v;
      },
      [&]() -> std::optional<FullPlancostInput> {
        dirty = false;
        return rebuilt;
      },
      []() {return true;});
    assert(res.status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(res.unknown_queries == 0U);
    assert(res.discarded_query_count == 2U);
  }

  // B16: Continuous geometry changes hit max_geometry_rebuilds
  {
    auto initial = make_input(2U, 40U);
    FullPlancostConfig cfg;
    cfg.planning_horizon = 2U;
    cfg.max_geometry_rebuilds = 2U;
    std::size_t epoch_step = 0U;
    const auto res = run_full_plancost(initial, cfg,
      [](std::size_t s, std::size_t t, const FullPlancostInput & cur) {
        return ok_rel(s, t, cur, 2.0);
      },
      [&]() {
        RollingDecisionValidity v;
        v.frozen_geometry = initial.geometry;
        v.current_geometry = initial.geometry;
        v.current_geometry.width += 1U + epoch_step;
        return v;
      },
      [&]() -> std::optional<FullPlancostInput> {
        ++epoch_step;
        return make_input(2U, 40U + epoch_step, 1U,
          {100U + epoch_step, 100U, 0.05, 0.0, 0.0, 0.0, "map"});
      },
      []() {return true;});
    assert(res.status == FullPlancostDecisionStatus::MAP_REBUILD_REQUIRED);
    assert(res.geometry_rebuild_count == 2U);
  }

  // B17: Episode remaining budget insufficient (11 old + 16 needed > episode_query_limit=20)
  // Must reject BEFORE submitting any new matrix query, keeping total submissions at 11!
  {
    const auto initial = make_input(4U, 50U);
    const auto rebuilt = make_input(4U, 51U, 1U, {120U, 100U, 0.05, 0.0, 0.0, 0.0, "map"});
    FullPlancostConfig cfg;
    cfg.planning_horizon = 4U;
    cfg.episode_query_limit = 20U;
    bool dirty = false;
    std::size_t q_count = 0U;
    const auto res = run_full_plancost(initial, cfg,
      [&](std::size_t s, std::size_t t, const FullPlancostInput & cur) {
        ++q_count;
        if (cur.batch_id == 50U && q_count == 11U) {dirty = true;}
        return ok_rel(s, t, cur, 2.0);
      },
      [&]() {
        RollingDecisionValidity v;
        v.frozen_geometry = initial.geometry;
        v.current_geometry = dirty ? rebuilt.geometry : initial.geometry;
        return v;
      },
      [&]() -> std::optional<FullPlancostInput> {
        dirty = false;
        return rebuilt;
      },
      []() {return true;});
    assert(res.status == FullPlancostDecisionStatus::RESOURCE_EXHAUSTED);
    assert(res.selected_first == 0U && res.selected_sequence.empty());
    assert(res.actually_submitted_query_count == 11U);
    assert(res.discarded_query_count == 11U);
    assert(res.episode_cumulative_query_count == 11U);
    assert(q_count == 11U);
  }
  // R03 core: Exact-fit episode_query_limit = 27 (11 old + 16 new) succeeds.
  {
    const auto initial = make_input(4U, 52U);
    const auto rebuilt = make_input(4U, 53U, 1U, {120U, 100U, 0.05, 0.0, 0.0, 0.0, "map"});
    FullPlancostConfig cfg;
    cfg.planning_horizon = 4U;
    cfg.episode_query_limit = 27U;
    bool dirty = false;
    std::size_t q_count = 0U;
    const auto res = run_full_plancost(initial, cfg,
      [&](std::size_t s, std::size_t t, const FullPlancostInput & cur) {
        ++q_count;
        if (cur.batch_id == 52U && q_count == 11U) {dirty = true;}
        return ok_rel(s, t, cur, 2.0);
      },
      [&]() {
        RollingDecisionValidity v;
        v.frozen_geometry = initial.geometry;
        v.current_geometry = dirty ? rebuilt.geometry : initial.geometry;
        return v;
      },
      [&]() -> std::optional<FullPlancostInput> {
        dirty = false;
        return rebuilt;
      },
      []() {return true;});
    assert(res.status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(res.actually_submitted_query_count == 27U);
    assert(res.discarded_query_count == 11U);
    assert(res.episode_cumulative_query_count == 27U);
  }
}

void run_c_core_group()
{
  const auto in = make_input(2U, 60U);
  FullPlancostConfig cfg;
  cfg.planning_horizon = 2U;

  // C01: Normal planned
  assert(run_full_plancost(in, cfg, [](std::size_t s, std::size_t t, const FullPlancostInput & c) {
    return ok_rel(s, t, c, 2.0);
  }).status == FullPlancostDecisionStatus::DECISION_SELECTED);

  // C02: Trusted unreachable (if one pair is unreachable, another sequence may still succeed, or NO_SAFE_TARGET if all)
  {
    const auto res = run_full_plancost(in, cfg, [](std::size_t s, std::size_t t, const FullPlancostInput & c) {
      auto r = ok_rel(s, t, c, 2.0);
      if (s == 1U && t == 2U) {
        r.status = FullPlancostRelationStatus::TRUSTED_UNREACHABLE;
        r.path_length_m = kInfinity;
      }
      return r;
    });
    assert(res.status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(res.trusted_unreachable_queries == 1U);
    assert(res.selected_first == 2U);
  }

  // C03 & C04: Ordinary failure / timeout with confirmed cleanup -> UNKNOWN -> PARTIAL_MATRIX_UNUSABLE
  {
    const auto res = run_full_plancost(in, cfg, [](std::size_t s, std::size_t t, const FullPlancostInput & c) {
      auto r = ok_rel(s, t, c, 2.0);
      if (s == 0U && t == 1U) {
        r.status = FullPlancostRelationStatus::UNKNOWN;
        r.reason = "TIMEOUT_CLEANUP_CONFIRMED";
      }
      return r;
    });
    assert(res.status == FullPlancostDecisionStatus::PARTIAL_MATRIX_UNUSABLE);
  }

  // C05-C07, C09, C15-C16: Unconfirmed terminal or unconfirmed cleanup -> SAFETY_BLOCKED
  for (const auto mode_case : {0, 1, 2}) {
    const auto res = run_full_plancost(in, cfg, [mode_case](std::size_t s, std::size_t t, const FullPlancostInput & c) {
      auto r = ok_rel(s, t, c, 2.0);
      if (s == 0U && t == 2U) {
        if (mode_case == 0) {r.action_terminal_confirmed = false;}
        if (mode_case == 1) {r.cleanup_confirmed = false;}
        if (mode_case == 2) {r.action_terminal_confirmed = false; r.cleanup_confirmed = false;}
      }
      return r;
    });
    assert(res.status == FullPlancostDecisionStatus::SAFETY_BLOCKED);
    assert(res.actually_submitted_query_count == 2U);  // C15: stops immediately, no further submissions
    assert(res.selected_first == 0U);  // C16: no target for navigation
  }

  // C10-C12: Identity mismatch (wrong batch, wrong edge, wrong goal endpoint) -> SAFETY_BLOCKED
  for (const auto id_case : {0, 1, 2}) {
    const auto res = run_full_plancost(in, cfg, [id_case](std::size_t s, std::size_t t, const FullPlancostInput & c) {
      auto r = ok_rel(s, t, c, 2.0);
      if (id_case == 0) {r.batch_id = 999U;}
      if (id_case == 1) {r.target_node = (t == 1U ? 2U : 1U);}
      if (id_case == 2) {r.verified_goal = Point2d{99.0, 99.0};}
      return r;
    });
    assert(res.status == FullPlancostDecisionStatus::SAFETY_BLOCKED);
  }

  // C13: Invalid path length (NaN or negative) -> UNKNOWN -> PARTIAL_MATRIX_UNUSABLE
  for (double bad_len : {-1.0, std::numeric_limits<double>::quiet_NaN()}) {
    const auto res = run_full_plancost(in, cfg, [bad_len](std::size_t s, std::size_t t, const FullPlancostInput & c) {
      auto r = ok_rel(s, t, c, 2.0);
      if (s == 1U && t == 2U) {r.path_length_m = bad_len;}
      return r;
    });
    assert(res.status == FullPlancostDecisionStatus::PARTIAL_MATRIX_UNUSABLE);
  }

  // R04 core: Deadline expiry, post-DP geometry change (blocked), and post-DP content-only update (allowed)
  {
    std::size_t calls = 0U;
    const auto res_expired = run_full_plancost(in, cfg,
      [&](std::size_t s, std::size_t t, const FullPlancostInput & c) {
        ++calls;
        return ok_rel(s, t, c, 2.0);
      },
      {}, {}, []() {return true;},
      [&]() {return calls >= 2U;});
    assert(res_expired.status == FullPlancostDecisionStatus::PLANNER_TEMPORARY_FAILURE);
    assert(calls == 2U);
    assert(res_expired.selected_first == 0U);
  }
  {
    std::size_t probe_calls = 0U;
    const auto res_post_dp_geom = run_full_plancost(in, cfg,
      [](std::size_t s, std::size_t t, const FullPlancostInput & c) {return ok_rel(s, t, c, 2.0);},
      [&]() {
        ++probe_calls;
        RollingDecisionValidity v;
        v.frozen_geometry = in.geometry;
        v.current_geometry = probe_calls >= 11U ?
          RollingGeometry{120U, 100U, 0.05, 0.0, 0.0, 0.0, "map"} : in.geometry;
        return v;
      },
      {}, []() {return true;});
    assert(res_post_dp_geom.status == FullPlancostDecisionStatus::MAP_REBUILD_REQUIRED);
    assert(res_post_dp_geom.selected_first == 0U);
    assert(res_post_dp_geom.discarded_query_count == 4U);
  }
  {
    std::size_t probe_calls = 0U;
    const auto res_post_dp_content = run_full_plancost(in, cfg,
      [](std::size_t s, std::size_t t, const FullPlancostInput & c) {return ok_rel(s, t, c, 2.0);},
      [&]() {
        ++probe_calls;
        RollingDecisionValidity v;
        v.frozen_geometry = in.geometry;
        v.current_geometry = in.geometry;
        v.cost_content_changed = probe_calls >= 11U;
        return v;
      },
      {}, []() {return true;});
    assert(res_post_dp_content.status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(res_post_dp_content.matrix_status == "ROLLING_PLANNER_MATRIX");
    assert(res_post_dp_content.selected_first != 0U);
  }
}

void run_f_group()
{
  // Construct a clean non-degenerate 4-candidate asymmetric problem:
  // - Robot at (0, 0), heading_rad = 0.0 (pointing +x)
  // - Candidates:
  //   1: (3.0, 3.0)   (cos ~ 0.707) -> DP optimal 1->2->3->4 = 5.0
  //   2: (3.0, -3.0)  (cos ~ 0.707) -> fixed-first 2->3->4->1 = 7.5 (outside 10% band [5.0, 5.5])
  //   3: (1.5, 0.0)   (cos = 1.0)   -> fixed-first 3->1->2->4 = 5.2 (inside band, wins DIRECTION)
  //   4: (-3.0, 0.0)  (cos = -1.0)  -> fixed-first 4->1->2->3 = 5.3 (inside band, wins DA)
  FullPlancostInput in;
  in.session_id = "f-session";
  in.batch_id = 100U;
  in.source_revision = "rev";
  in.frame_id = "map";
  in.epoch = 1U;
  in.geometry = {100U, 100U, 0.05, 0.0, 0.0, 0.0, "map"};
  in.robot_position = {0.0, 0.0};
  in.robot_heading_rad = 0.0;
  in.robot_heading_valid = true;
  in.candidates = {
    {1U, {3.0, 3.0}},
    {2U, {3.0, -3.0}},
    {3U, {1.5, 0.0}},
    {4U, {-3.0, 0.0}},
  };

  CostMatrix m(4U);
  m(0, 1) = 1.0; m(0, 2) = 3.5; m(0, 3) = 1.2; m(0, 4) = 2.3;
  m(1, 2) = 1.0; m(1, 3) = 2.5; m(1, 4) = 2.5;
  m(2, 1) = 5.0; m(2, 3) = 1.0; m(2, 4) = 2.0;
  m(3, 1) = 1.0; m(3, 2) = 3.0; m(3, 4) = 2.0;
  m(4, 1) = 1.0; m(4, 2) = 4.8; m(4, 3) = 4.8;

  auto matrix_query = [&](std::size_t s, std::size_t t, const FullPlancostInput & cur) {
      return ok_rel(s, t, cur, m(s, t));
    };

  FullPlancostConfig cfg;
  cfg.planning_horizon = 8U;
  cfg.relative_cost_slack = 0.10;
  cfg.orientation_weight = 0.20;

  // F01 & F06: DP + brute-force exact-K check for every fixed first candidate
  cfg.mode = FullPlancostMode::DP;
  const auto r_dp = run_full_plancost(in, cfg, matrix_query);
  assert(r_dp.status == FullPlancostDecisionStatus::DECISION_SELECTED);
  assert(r_dp.selected_first == 1U);
  assert((r_dp.selected_sequence == std::vector<std::size_t>{1U, 2U, 3U, 4U}));

  std::array<double, 5> bf_cost{kInfinity, kInfinity, kInfinity, kInfinity, kInfinity};
  std::array<std::vector<std::size_t>, 5> bf_seq;
  std::vector<std::size_t> perm{1U, 2U, 3U, 4U};
  do {
    const double c = m(0, perm[0]) + m(perm[0], perm[1]) + m(perm[1], perm[2]) + m(perm[2], perm[3]);
    if (c < bf_cost[perm[0]]) {
      bf_cost[perm[0]] = c;
      bf_seq[perm[0]] = perm;
    }
  } while (std::next_permutation(perm.begin(), perm.end()));
  assert(std::abs(bf_cost[1] - 5.0) < 1.0e-9 && (bf_seq[1] == std::vector<std::size_t>{1U, 2U, 3U, 4U}));
  assert(std::abs(bf_cost[2] - 7.5) < 1.0e-9 && (bf_seq[2] == std::vector<std::size_t>{2U, 3U, 4U, 1U}));
  assert(std::abs(bf_cost[3] - 5.2) < 1.0e-9 && (bf_seq[3] == std::vector<std::size_t>{3U, 1U, 2U, 4U}));
  assert(std::abs(bf_cost[4] - 5.3) < 1.0e-9 && (bf_seq[4] == std::vector<std::size_t>{4U, 1U, 2U, 3U}));
  for (std::size_t i = 1U; i <= 4U; ++i) {
    assert(std::abs(r_dp.competition->costs[i] - bf_cost[i]) < 1.0e-9);
  }

  // F02: DA selects 4 with exact sequence {4, 1, 2, 3}
  cfg.mode = FullPlancostMode::DISTANCE_ADVANTAGE;
  const auto r_da = run_full_plancost(in, cfg, matrix_query);
  assert(r_da.status == FullPlancostDecisionStatus::DECISION_SELECTED);
  assert(r_da.selected_first == 4U);
  assert((r_da.selected_sequence == std::vector<std::size_t>{4U, 1U, 2U, 3U}));
  assert(r_da.selected_first != r_dp.selected_first);

  // F03: DIRECTION selects 3 with exact sequence {3, 1, 2, 4}
  cfg.mode = FullPlancostMode::DIRECTION;
  const auto r_dir = run_full_plancost(in, cfg, matrix_query);
  assert(r_dir.status == FullPlancostDecisionStatus::DECISION_SELECTED);
  assert(r_dir.selected_first == 3U);
  assert((r_dir.selected_sequence == std::vector<std::size_t>{3U, 1U, 2U, 4U}));
  assert(r_dir.selected_first != r_dp.selected_first);

  // F04 & F10: DA_DIRECTION joint score verification against reference numbers
  cfg.mode = FullPlancostMode::DISTANCE_AND_DIRECTION;
  const auto r_dad = run_full_plancost(in, cfg, matrix_query);
  assert(r_dad.status == FullPlancostDecisionStatus::DECISION_SELECTED);
  assert(r_dad.selected_first == 1U);
  assert((r_dad.selected_sequence == std::vector<std::size_t>{1U, 2U, 3U, 4U}));
  assert(r_dad.first_goal_evaluation.has_value());
  assert(r_dad.first_goal_evaluation->reference_mode == DistanceReferenceMode::FRONTIER_PROXY);
  assert(r_dad.first_goal_evaluation->physical_distance_source == "PLANNER_PATH_LENGTH_METRES");
  const auto find_score = [&](std::size_t first) {
      const auto it = std::find_if(r_dad.first_goal_evaluation->candidates.begin(),
        r_dad.first_goal_evaluation->candidates.end(),
        [first](const auto & s) {return s.first == first;});
      assert(it != r_dad.first_goal_evaluation->candidates.end());
      return *it;
    };
  const auto s1 = find_score(1U);
  const auto s2 = find_score(2U);
  const auto s3 = find_score(3U);
  const auto s4 = find_score(4U);
  assert(s1.in_cost_band && std::abs(s1.fixed_first_cost - 5.0) < 1.0e-9 &&
    std::abs(s1.combined_score - 0.576203965) < 1.0e-6);
  assert(!s2.in_cost_band && std::abs(s2.fixed_first_cost - 7.5) < 1.0e-9);
  assert(s3.in_cost_band && std::abs(s3.fixed_first_cost - 5.2) < 1.0e-9 &&
    std::abs(s3.direction_cos - 1.0) < 1.0e-9 &&
    std::abs(s3.combined_score - 0.547826087) < 1.0e-6);
  assert(s4.in_cost_band && std::abs(s4.fixed_first_cost - 5.3) < 1.0e-9 &&
    std::abs(s4.direction_cos + 1.0) < 1.0e-9 &&
    std::abs(s4.combined_score - 0.336231884) < 1.0e-6);

  // Additional R07 verification: case where DA_DIRECTION picks a DIFFERENT first target than pure DP
  // (heading +x points at candidate 3 while pure DP starts at candidate 1 pointing backward -x)
  {
    FullPlancostInput in_diff = in;
    in_diff.candidates = {
      {1U, {-2.0, 0.0}},
      {2U, {-2.5, 3.0}},
      {3U, {2.0, 0.0}},
      {4U, {2.2, 3.0}},
    };
    CostMatrix m_diff(4U);
    m_diff(0, 1) = 1.0; m_diff(0, 2) = 3.0; m_diff(0, 3) = 1.1; m_diff(0, 4) = 4.0;
    m_diff(1, 2) = 1.0; m_diff(1, 3) = 2.5; m_diff(1, 4) = 2.5;
    m_diff(2, 1) = 4.0; m_diff(2, 3) = 1.0; m_diff(2, 4) = 2.5;
    m_diff(3, 1) = 3.0; m_diff(3, 2) = 3.0; m_diff(3, 4) = 1.5;
    m_diff(4, 1) = 1.0; m_diff(4, 2) = 3.0; m_diff(4, 3) = 3.0;
    // 1->2->3->4 = 1.0 + 1.0 + 1.0 + 1.5 = 4.5 (pure DP winner)
    // 3->4->1->2 = 1.1 + 1.5 + 1.0 + 1.0 = 4.6 (<= 4.95 slack, wins DA_DIRECTION via cos=1.0)
    auto q_diff = [&](std::size_t s, std::size_t t, const FullPlancostInput & c) {
        return ok_rel(s, t, c, m_diff(s, t));
      };
    cfg.mode = FullPlancostMode::DP;
    const auto dp_diff = run_full_plancost(in_diff, cfg, q_diff);
    assert(dp_diff.selected_first == 1U);
    cfg.mode = FullPlancostMode::DISTANCE_AND_DIRECTION;
    const auto dad_diff = run_full_plancost(in_diff, cfg, q_diff);
    assert(dad_diff.selected_first == 3U && dad_diff.selected_first != dp_diff.selected_first);
    assert((dad_diff.selected_sequence == std::vector<std::size_t>{3U, 4U, 1U, 2U}));
  }

  // R07 neutral direction verification when robot_heading_valid == false
  {
    FullPlancostInput in_no_heading = in;
    in_no_heading.robot_heading_valid = false;
    cfg.mode = FullPlancostMode::DISTANCE_AND_DIRECTION;
    const auto res_no_h = run_full_plancost(in_no_heading, cfg, matrix_query);
    assert(res_no_h.status == FullPlancostDecisionStatus::DECISION_SELECTED);
    for (const auto & sc : res_no_h.first_goal_evaluation->candidates) {
      assert(std::abs(sc.direction_cos) < 1.0e-12);
    }
    assert(res_no_h.selected_first == r_da.selected_first);
    cfg.mode = FullPlancostMode::DISTANCE_AND_DIRECTION;
  }

  // F05: Asymmetric directed matrix check (reversing C(1,2) vs C(2,1))
  assert(m(1, 2) != m(2, 1));

  // F07: K_eff = min(8, M)
  for (std::size_t m_val : {1U, 2U, 3U, 4U}) {
    const auto sub_in = make_input(m_val);
    const auto sub_res = run_full_plancost(sub_in, cfg,
      [](std::size_t s, std::size_t t, const FullPlancostInput & c) {return ok_rel(s, t, c, 2.0);});
    assert(sub_res.effective_horizon == m_val);
    assert(sub_res.selected_sequence.size() == m_val);
  }

  // F08: UNKNOWN never converted to Euclidean distance
  {
    const auto unk = run_full_plancost(in, cfg,
      [&](std::size_t s, std::size_t t, const FullPlancostInput & cur) {
        auto r = ok_rel(s, t, cur, m(s, t));
        if (s == 2U && t == 3U) {
          r.status = FullPlancostRelationStatus::UNKNOWN;
          r.path_length_m = kInfinity;
        }
        return r;
      });
    assert(unk.status == FullPlancostDecisionStatus::PARTIAL_MATRIX_UNUSABLE);
  }

  // F09: TRUSTED_UNREACHABLE blocking all exact-K sequences -> NO_SAFE_TARGET
  {
    const auto unr = run_full_plancost(in, cfg,
      [&](std::size_t s, std::size_t t, const FullPlancostInput & cur) {
        auto r = ok_rel(s, t, cur, m(s, t));
        if (s == 0U) {
          r.status = FullPlancostRelationStatus::TRUSTED_UNREACHABLE;
          r.path_length_m = kInfinity;
        }
        return r;
      });
    assert(unr.status == FullPlancostDecisionStatus::NO_SAFE_TARGET);
  }

  // F10 & F11: DA/direction parameter verification & no risk/sensitivity query selection
  assert(std::abs(cfg.relative_cost_slack - 0.10) < 1.0e-12);
  assert(std::abs(cfg.orientation_weight - 0.20) < 1.0e-12);
  assert(r_dad.submitted_queries == 16U);
}
}  // namespace

int main()
{
  run_a_group();
  run_b_group();
  run_c_core_group();
  run_f_group();
  std::cout << "PASS tag_ch2_v6_1_core_acceptance (A01-A16, B01-B18, C-core, F01-F11)\n";
  return 0;
}
