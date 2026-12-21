#include "tag_ch2_path_refinement/tag_ch2_candidate_contract.hpp"
#include "tag_ch2_path_refinement/tag_ch2_full_plancost.hpp"

#ifdef NDEBUG
#error "test_tag_ch2_v6_7_candidate_gain_prefilter must compile with NDEBUG undefined"
#endif

#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace
{
using namespace tag_ch2;

CandidatePoolBuildRequest make_base_request(
  const std::vector<CandidateInput> & candidates,
  double candidate_gain_exponent,
  std::size_t max_candidates = 4U)
{
  CandidatePoolBuildRequest req;
  req.candidate_pool_snapshot_id = 100U;
  req.map_geometry = {400U, 400U, 0.05, {0.0, 0.0}, 0.0};
  req.map_frame_id = "map";
  req.robot_pose.position = {1.0, 1.0};
  req.robot_pose.yaw = 0.0;
  req.robot_pose.frame_id = "map";
  req.robot_pose.timestamp_ns = 10000000000LL;
  req.robot_pose.pose_source = "test";
  req.batch_metadata.source_kind = CandidateSourceKind::FRONTIER_EXPLORER;
  req.batch_metadata.processing_mode = CandidateProcessingMode::NORMAL;
  req.batch_metadata.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
  req.batch_metadata.source_label = "v6_7_test";
  req.batch_metadata.batch_id = 1U;
  req.candidates = candidates;
  req.max_candidates = max_candidates;
  // Unified path cost remains strictly unchanged for FULL_PLANCOST: wd=1, sr=0, ge=0.
  req.unified_cost = {1.0, 0.0, 0.0, EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED, 0.0, 0.0, 1.0e-9};
  req.candidate_gain_exponent = candidate_gain_exponent;
  req.parameter_version = 42U;
  req.map_association.status = SourceAssociationStatus::NOT_VERIFIED;
  return req;
}

CandidateInput make_cand(
  std::size_t src_idx, double x, double y, int size,
  bool has_goal = true, std::optional<Point2d> center_override = std::nullopt)
{
  CandidateInput c;
  c.source_index = src_idx;
  c.source_kind = CandidateSourceKind::FRONTIER_EXPLORER;
  c.processing_mode = CandidateProcessingMode::NORMAL;
  c.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
  c.source_frame_id = "map";
  c.centroid = {x, y};
  c.center_point = center_override ? *center_override : Point2d{x, y};
  if (has_goal) {
    c.goal_point = Point2d{x, y};
  }
  c.frontier_size = size;
  return c;
}

void test_alpha0_regression_and_n_le_4_invariance()
{
  // N = 3 (<= 4): alpha=0.0 vs alpha=0.5 must keep 100% identical pool members AND pooled IDs.
  // Distances from (1,1): src0=2.0 (sz=5), src1=3.0 (sz=100), src2=4.0 (sz=400).
  // Under alpha=0.5: S0=2/sqrt(5)=0.894, S1=3/10=0.30, S2=4/20=0.20 (prefilter order: 2,1,0),
  // yet pooled IDs must remain in original normalized_less order: 0->id1, 1->id2, 2->id3!
  const std::vector<CandidateInput> cands = {
    make_cand(0U, 3.0, 1.0, 5),
    make_cand(1U, 4.0, 1.0, 100),
    make_cand(2U, 5.0, 1.0, 400),
  };

  const auto r0 = build_candidate_pool_snapshot(make_base_request(cands, 0.0, 4U));
  const auto r05 = build_candidate_pool_snapshot(make_base_request(cands, 0.5, 4U));
  assert(r0.status == CandidatePoolBuildStatus::VALID);
  assert(r05.status == CandidatePoolBuildStatus::VALID);
  assert(r0.snapshot->candidates().size() == 3U);
  assert(r05.snapshot->candidates().size() == 3U);

  for (std::size_t i = 0U; i < 3U; ++i) {
    assert(r0.snapshot->candidates()[i].candidate_id == i + 1U);
    assert(r05.snapshot->candidates()[i].candidate_id == i + 1U);
    assert(r0.snapshot->candidates()[i].candidate.source.source_index ==
      r05.snapshot->candidates()[i].candidate.source.source_index);
    assert(r05.snapshot->candidates()[i].candidate.source.source_index == i);
    // alpha=0 regression: prefilter_rank == sorted_position + 1 == pooled_candidate_id
    assert(r0.snapshot->normalized_candidates()[i].prefilter_rank == i + 1U);
    assert(r0.snapshot->normalized_candidates()[i].admitted_to_pool);
    assert(r0.snapshot->normalized_candidates()[i].pooled_candidate_id == i + 1U);
  }
  // Under alpha=0.5, prefilter_rank differs from pooled_candidate_id!
  const auto & norm05 = r05.snapshot->normalized_candidates();
  assert(norm05[0].source.source_index == 0U && norm05[0].prefilter_rank == 3U && norm05[0].pooled_candidate_id == 1U);
  assert(norm05[1].source.source_index == 1U && norm05[1].prefilter_rank == 2U && norm05[1].pooled_candidate_id == 2U);
  assert(norm05[2].source.source_index == 2U && norm05[2].prefilter_rank == 1U && norm05[2].pooled_candidate_id == 3U);
  assert(std::abs(norm05[1].prefilter_score - 0.30) < 1e-12);
  assert(std::abs(norm05[2].prefilter_score - 0.20) < 1e-12);

  // Also check N = 4 (exact boundary)
  auto cands4 = cands;
  cands4.push_back(make_cand(3U, 6.0, 1.0, 900));
  const auto r4_0 = build_candidate_pool_snapshot(make_base_request(cands4, 0.0, 4U));
  const auto r4_05 = build_candidate_pool_snapshot(make_base_request(cands4, 0.5, 4U));
  assert(r4_0.status == CandidatePoolBuildStatus::VALID && r4_05.status == CandidatePoolBuildStatus::VALID);
  for (std::size_t i = 0U; i < 4U; ++i) {
    assert(r4_0.snapshot->candidates()[i].candidate.source.source_index ==
      r4_05.snapshot->candidates()[i].candidate.source.source_index);
    assert(r4_05.snapshot->candidates()[i].candidate_id == i + 1U);
  }
}

void test_n_gt_4_member_change_deterministic_ids_and_full_plancost_isolation()
{
  // N = 6 (> 4), robot at (1,1):
  // src0: d=2.0, sz=4   -> S0(0.5) = 1.000
  // src1: d=2.5, sz=4   -> S1(0.5) = 1.250  (OUT under alpha=0.5!)
  // src2: d=3.0, sz=4   -> S2(0.5) = 1.500  (OUT under alpha=0.5!)
  // src3: d=3.5, sz=16  -> S3(0.5) = 0.875  (IN)
  // src4: d=4.0, sz=64  -> S4(0.5) = 0.500  (IN)
  // src5: d=5.0, sz=100 -> S5(0.5) = 0.500  (IN; tie with src4 -> src4 wins tie because smaller heuristic_start_cost 4.0 < 5.0)
  const std::vector<CandidateInput> cands = {
    make_cand(0U, 3.0, 1.0, 4),
    make_cand(1U, 3.5, 1.0, 4),
    make_cand(2U, 4.0, 1.0, 4),
    make_cand(3U, 4.5, 1.0, 16),
    make_cand(4U, 5.0, 1.0, 64),
    make_cand(5U, 6.0, 1.0, 100),
  };

  const auto r0 = build_candidate_pool_snapshot(make_base_request(cands, 0.0, 4U));
  const auto r05 = build_candidate_pool_snapshot(make_base_request(cands, 0.5, 4U));
  assert(r0.status == CandidatePoolBuildStatus::VALID);
  assert(r05.status == CandidatePoolBuildStatus::VALID);

  // alpha=0 admits {0, 1, 2, 3}
  std::vector<std::size_t> pool0_srcs;
  for (const auto & e : r0.snapshot->candidates()) {
    pool0_srcs.push_back(e.candidate.source.source_index);
  }
  assert((pool0_srcs == std::vector<std::size_t>{0U, 1U, 2U, 3U}));

  // alpha=0.5 admits {0, 3, 4, 5}, and assigns pooled IDs 1..4 in original normalized_less order!
  std::vector<std::size_t> pool05_srcs;
  for (const auto & e : r05.snapshot->candidates()) {
    pool05_srcs.push_back(e.candidate.source.source_index);
  }
  assert((pool05_srcs == std::vector<std::size_t>{0U, 3U, 4U, 5U}));

  // Verify prefilter_rank vs sorted_position vs pooled_candidate_id separation
  const auto & norm05 = r05.snapshot->normalized_candidates();
  assert(norm05.size() == 6U);
  // src4 (idx 4): S=0.5, d=4.0 -> prefilter_rank=1, pooled_id=3
  assert(norm05[4].source.source_index == 4U && norm05[4].prefilter_rank == 1U &&
    norm05[4].admitted_to_pool && norm05[4].pooled_candidate_id == 3U);
  // src5 (idx 5): S=0.5, d=5.0 -> prefilter_rank=2, pooled_id=4
  assert(norm05[5].source.source_index == 5U && norm05[5].prefilter_rank == 2U &&
    norm05[5].admitted_to_pool && norm05[5].pooled_candidate_id == 4U);
  // src3 (idx 3): S=0.875 -> prefilter_rank=3, pooled_id=2
  assert(norm05[3].source.source_index == 3U && norm05[3].prefilter_rank == 3U &&
    norm05[3].admitted_to_pool && norm05[3].pooled_candidate_id == 2U);
  // src0 (idx 0): S=1.0 -> prefilter_rank=4, pooled_id=1
  assert(norm05[0].source.source_index == 0U && norm05[0].prefilter_rank == 4U &&
    norm05[0].admitted_to_pool && norm05[0].pooled_candidate_id == 1U);
  // src1 (idx 1) & src2 (idx 2): excluded, pooled_id == nullopt
  assert(!norm05[1].admitted_to_pool && !norm05[1].pooled_candidate_id.has_value() && norm05[1].prefilter_rank == 5U);
  assert(!norm05[2].admitted_to_pool && !norm05[2].pooled_candidate_id.has_value() && norm05[2].prefilter_rank == 6U);

  // Verify FULL_PLANCOST DP/DA uses ONLY Nav2 planned path lengths (never prefilter_score!)
  // Run FULL_PLANCOST on r05->snapshot with synthetic exact path lengths where
  // pooled_id=1 (src0) has planned length 1.0, others have 10.0 -> must pick pooled_id=1 (src0),
  // even though src4/src5 had much better prefilter_score!
  FullPlancostConfig fp_cfg;
  fp_cfg.mode = FullPlancostMode::DISTANCE_AND_DIRECTION;
  fp_cfg.planning_horizon = 3U;
  fp_cfg.relative_cost_slack = 0.10;
  fp_cfg.orientation_weight = 0.20;

  FullPlancostInput fp_in;
  fp_in.session_id = "v67-test";
  fp_in.batch_id = 1U;
  fp_in.decision_id = 1U;
  fp_in.snapshot_id = r05.snapshot->snapshot_id();
  fp_in.source_revision = "rev";
  fp_in.frame_id = "map";
  fp_in.epoch = 1U;
  fp_in.geometry = {400U, 400U, 0.05, 0.0, 0.0, 0.0, "map"};
  fp_in.robot_position = r05.snapshot->robot_pose().position;
  for (const auto & e : r05.snapshot->candidates()) {
    fp_in.candidates.push_back({e.candidate.source.source_index, e.candidate.representative_position});
  }
  const auto fp_out = run_full_plancost(
    fp_in, fp_cfg,
    [](std::size_t src, std::size_t dst, const FullPlancostInput & in) {
      FullPlancostRelationResult o;
      o.status = FullPlancostRelationStatus::PLANNED;
      o.source_node = src;
      o.target_node = dst;
      o.session_id = in.session_id;
      o.batch_id = in.batch_id;
      o.frame_id = in.frame_id;
      o.epoch = in.epoch;
      o.action_terminal_confirmed = true;
      o.cleanup_confirmed = true;
      if (src == 0U && dst == 1U) {
        o.path_length_m = 1.0;
      } else if (src == 0U) {
        o.path_length_m = 10.0;
      } else {
        o.path_length_m = 2.0;
      }
      return o;
    });
  assert(fp_out.status == FullPlancostDecisionStatus::DECISION_SELECTED);
  assert(fp_out.selected_first == 1U);
  // Optimal 3-step path starting at 1: 1.0 + 2.0 + 2.0 = 5.0 (NOT polluted by prefilter_score!)
  assert(!fp_out.solved_layer_first_targets.empty());
  for (const auto & ft : fp_out.solved_layer_first_targets) {
    if (ft.first == 1U) {
      assert(std::abs(ft.fixed_first_cost - 5.0) < 1e-9);
    }
  }
}

void test_cutoff_boundary_tie_breaking()
{
  // Position 4 vs 5 exact tie in prefilter_score S = 2.0 under alpha = 0.5:
  // src0,1,2: S < 1.0 (clearly admitted)
  // src3: d=4.0, sz=4  -> S = 4/2 = 2.0
  // src4: d=6.0, sz=9  -> S = 6/3 = 2.0  (tie! src3 wins because smaller heuristic_start_cost 4.0 < 6.0)
  // src5: d=4.0, sz=4  -> S = 4/2 = 2.0, same distance as src3, larger x/source_index -> loses to src3
  const std::vector<CandidateInput> cands = {
    make_cand(0U, 2.0, 1.0, 4),   // d=1, S=0.5
    make_cand(1U, 2.5, 1.0, 4),   // d=1.5, S=0.75
    make_cand(2U, 2.8, 1.0, 4),   // d=1.8, S=0.9
    make_cand(4U, 7.0, 1.0, 9),   // d=6.0, S=2.0
    make_cand(5U, 5.0, 1.0, 4),   // d=4.0, S=2.0 (x=5.0, y=1.0)
    make_cand(3U, 1.0, 5.0, 4),   // d=4.0, S=2.0 (x=1.0, y=5.0 -> smaller rep.x=1.0 < 5.0 wins!)
  };
  const auto res = build_candidate_pool_snapshot(make_base_request(cands, 0.5, 4U));
  assert(res.status == CandidatePoolBuildStatus::VALID);
  std::set<std::size_t> admitted_srcs;
  for (const auto & e : res.snapshot->candidates()) {
    admitted_srcs.insert(e.candidate.source.source_index);
  }
  assert((admitted_srcs == std::set<std::size_t>{0U, 1U, 2U, 3U}));
}

void test_invalid_inputs_and_representative_fallback()
{
  const std::vector<CandidateInput> valid_cands = {make_cand(0U, 2.0, 1.0, 10)};
  // Negative, NaN, +Inf candidate_gain_exponent must be rejected
  for (double bad_alpha : {-0.01, std::numeric_limits<double>::quiet_NaN(),
      std::numeric_limits<double>::infinity()})
  {
    const auto r = build_candidate_pool_snapshot(make_base_request(valid_cands, bad_alpha, 4U));
    assert(r.status == CandidatePoolBuildStatus::INVALID_ARGUMENT);
    assert(r.snapshot == nullptr);
  }

  // Extreme finite exponent causing std::pow(10.0, 1000.0) == +Inf -> silent underflow to 0.0
  // MUST be rejected (not silently scored as 0.0).
  {
    const std::vector<CandidateInput> overflow_cands = {
      make_cand(0U, 3.0, 1.0, 10),
    };
    const auto r_ov = build_candidate_pool_snapshot(make_base_request(overflow_cands, 1000.0, 4U));
    assert(r_ov.status == CandidatePoolBuildStatus::EMPTY);
    assert(r_ov.snapshot->normalized_candidates().empty());
    assert(r_ov.snapshot->rejected_candidates().size() == 1U);
    assert(r_ov.snapshot->rejected_candidates()[0].reason ==
      CandidateRejectionReason::NON_FINITE_HEURISTIC_COST);
  }

  // Non-positive frontier_size rejected; missing goal_point falls back to center_point
  const std::vector<CandidateInput> mixed = {
    make_cand(0U, 3.0, 1.0, 0),                                   // invalid size=0 -> rejected
    make_cand(1U, 3.0, 1.0, -5),                                  // invalid size=-5 -> rejected
    make_cand(2U, 9.0, 1.0, 16, false, Point2d{5.0, 1.0}),        // no goal_point -> CENTER_FALLBACK (5,1), d=4.0, S=4/4=1.0
    make_cand(3U, 30.0, 30.0, 16, true, Point2d{30.0, 30.0}),     // outside map -> rejected
  };
  const auto r = build_candidate_pool_snapshot(make_base_request(mixed, 0.5, 4U));
  assert(r.status == CandidatePoolBuildStatus::VALID);
  assert(r.snapshot->rejected_candidates().size() == 3U);
  assert(r.snapshot->normalized_candidates().size() == 1U);
  const auto & nc = r.snapshot->normalized_candidates()[0];
  assert(nc.source.source_index == 2U);
  assert(nc.position_source == RepresentativePositionSource::CENTER_FALLBACK);
  assert(std::abs(nc.robot_distance - 4.0) < 1e-12);
  assert(std::abs(nc.prefilter_score - 1.0) < 1e-12);
}

}  // namespace

int main()
{
  auto req = make_base_request({
      make_cand(0, 2, 1, 1), make_cand(1, 3, 1, 10), make_cand(2, 4, 1, 60),
      make_cand(3, 5, 1, 86), make_cand(4, 6, 1, 414), make_cand(5, 7, 1, 414)}, 0, 4);
  assert(build_candidate_pool_snapshot(req).snapshot->candidates().back().candidate.source.source_index == 3);
  req.reserve_largest_frontier = true;
  const auto result = build_candidate_pool_snapshot(req);
  assert(result.snapshot && result.snapshot->candidates().size() == 4);
  const auto & pool = result.snapshot->candidates();
  assert(pool[0].candidate.source.source_index == 0 && pool[2].candidate.source.source_index == 2);
  assert(pool[3].candidate.source.source_index == 4 && pool[3].candidate_id == 4);
  req.candidates[0].frontier_size = 500;
  assert(build_candidate_pool_snapshot(req).snapshot->candidates().back().candidate.source.source_index == 3);
  test_alpha0_regression_and_n_le_4_invariance();
  test_n_gt_4_member_change_deterministic_ids_and_full_plancost_isolation();
  test_cutoff_boundary_tie_breaking();
  test_invalid_inputs_and_representative_fallback();
  std::cout << "test_tag_ch2_v6_7_candidate_gain_prefilter: ALL PASS\n";
  return 0;
}
