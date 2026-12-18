#include "tag_ch2_path_refinement/tag_ch2_competition.hpp"
#include "tag_ch2_path_refinement/tag_ch2_da_etpp.hpp"
#include "tag_ch2_path_refinement/tag_ch2_decision_cycle.hpp"
#include "tag_ch2_path_refinement/tag_ch2_full_plancost.hpp"

#ifdef NDEBUG
#error "test_tag_ch2_v6_8_exhaustive_65536_and_four_mode must compile with NDEBUG undefined"
#endif

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace
{
using namespace tag_ch2;

constexpr double kTol = 1.0e-9;

bool approx_eq(double a, double b)
{
  if (a == kInfinity && b == kInfinity) {return true;}
  if (!std::isfinite(a) || !std::isfinite(b)) {return false;}
  return std::abs(a - b) <= kTol * std::max({1.0, std::abs(a), std::abs(b)});
}

// Fixed, documented 16-bit edge order for M=4:
// bits 0..3:  (0->1), (0->2), (0->3), (0->4)
// bits 4..15: (1->2),(1->3),(1->4),(2->1),(2->3),(2->4),(3->1),(3->2),(3->4),(4->1),(4->2),(4->3)
constexpr std::array<std::pair<std::size_t, std::size_t>, 16> kEdgeOrder = {{
  {0, 1}, {0, 2}, {0, 3}, {0, 4},
  {1, 2}, {1, 3}, {1, 4},
  {2, 1}, {2, 3}, {2, 4},
  {3, 1}, {3, 2}, {3, 4},
  {4, 1}, {4, 2}, {4, 3},
}};

double deterministic_edge_weight(std::size_t u, std::size_t v)
{
  return 1.0 + 0.37 * static_cast<double>(u) + 0.71 * static_cast<double>(v) +
         0.13 * static_cast<double>((u * 5U + v * 3U) % 7U);
}

struct OracleLayer
{
  bool feasible{false};
  double min_cost{kInfinity};
  std::array<double, 5> first_cost{kInfinity, kInfinity, kInfinity, kInfinity, kInfinity};
};

struct QueryBinding
{
  SteadyTimePoint requested_at, submitted_at, completed_at;
  Edge requested_edge;
  Edge verified_edge;
  std::uint64_t response_query_id{};
  std::uint64_t requested_decision_id{};
  FrozenSourceIdentity response_identity;
  OracleQueryState response_state{OracleQueryState::NOT_SUBMITTED};
  OracleB3Status response_b3_status{OracleB3Status::NOT_RUN};
  OracleFailureKind response_failure_kind{OracleFailureKind::NONE};
  AdmissionKind response_admission_kind{AdmissionKind::NO_RESULT};
  std::optional<double> response_admitted_cost;
  bool response_submitted{};
  bool response_finished{};
  bool response_contract_valid{};
  OracleCleanupStatus response_cleanup{OracleCleanupStatus::UNCONFIRMED};
};

class TrackingDecisionOracle final : public DecisionOracle
{
public:
  enum class Fault {NONE, IDENTITY, STALE, MISSING};
  Fault fault{Fault::NONE};
  SyntheticDecisionOracle synthetic;
  std::vector<QueryBinding> query_bindings;

  SteadyTimePoint now() const override {return synthetic.now();}
  std::optional<DecisionFreezeInput> acquire_initial_freeze() override
  {
    return synthetic.acquire_initial_freeze();
  }
  InitialFreezeFailure initial_freeze_failure() const override
  {
    return synthetic.initial_freeze_failure();
  }
  RefreezeAcquireResult acquire_refreeze(
    const FrozenSourceIdentity & identity, SteadyTimePoint deadline) override
  {
    return synthetic.acquire_refreeze(identity, deadline);
  }
  RefreezeActivationResult activate_refreeze(
    const FrozenSourceIdentity & identity, SteadyTimePoint deadline) override
  {
    return synthetic.activate_refreeze(identity, deadline);
  }
  OracleCurrencyObservation observe_currency(
    const FrozenSourceIdentity & identity, SteadyTimePoint at) override
  {
    return synthetic.observe_currency(identity, at);
  }
  std::map<Edge, RiskEligibility> observe_risks(
    const FrozenSourceIdentity & identity, SteadyTimePoint at) override
  {
    return synthetic.observe_risks(identity, at);
  }
  MotionHeadingObservation observe_motion_heading(
    const FrozenSourceIdentity & identity, SteadyTimePoint at) override
  {
    return synthetic.observe_motion_heading(identity, at);
  }
  std::optional<SteadyTimePoint> decision_deadline() const override
  {
    return synthetic.decision_deadline();
  }
  OracleQueryResponse submit_query(
    const Edge & edge, const FrozenSourceIdentity & identity, SteadyTimePoint at) override
  {
    OracleQueryResponse response = synthetic.submit_query(edge, identity, at);
    if (query_bindings.empty()) {
      if (fault == Fault::IDENTITY) {++response.verified_batch_id;}
      if (fault == Fault::STALE) {response.original_b3_status = OracleB3Status::STALE;}
      if (fault == Fault::MISSING) {response.physical_path_length_m.reset();}
    }
    query_bindings.push_back({
      at, response.submitted_at, response.completed_at,
      edge, response.verified_edge.value_or(Edge{}), response.query_id,
      identity.decision_id, response.source_identity, response.state,
      response.original_b3_status, response.failure_kind, response.admission_kind,
      response.admitted_cost, response.query_submitted, response.query_finished,
      response.contract_valid, response.cleanup});
    return response;
  }
  bool confirm_cleanup(SteadyTimePoint deadline) override
  {
    return synthetic.confirm_cleanup(deadline);
  }
  std::size_t episode_submitted_queries() const override
  {
    return synthetic.episode_submitted_queries();
  }
  std::size_t episode_query_limit() const override
  {
    return synthetic.episode_query_limit();
  }
  bool stop_requested() const override {return synthetic.stop_requested();}
};

// Independent permutation enumerator (no shared DP recurrence with production code).
OracleLayer enumerate_layer(const CostMatrix & mat, std::size_t m, std::size_t h)
{
  OracleLayer out;
  if (h == 1U) {
    for (std::size_t a = 1; a <= m; ++a) {
      const double c = mat(0, a);
      if (std::isfinite(c)) {
        out.feasible = true;
        out.first_cost[a] = std::min(out.first_cost[a], c);
        out.min_cost = std::min(out.min_cost, c);
      }
    }
  } else if (h == 2U) {
    for (std::size_t a = 1; a <= m; ++a) {
      const double c0 = mat(0, a);
      if (!std::isfinite(c0)) {continue;}
      for (std::size_t b = 1; b <= m; ++b) {
        if (b == a) {continue;}
        const double c1 = mat(a, b);
        if (!std::isfinite(c1)) {continue;}
        const double tot = c0 + c1;
        out.feasible = true;
        out.first_cost[a] = std::min(out.first_cost[a], tot);
        out.min_cost = std::min(out.min_cost, tot);
      }
    }
  } else if (h == 3U) {
    for (std::size_t a = 1; a <= m; ++a) {
      const double c0 = mat(0, a);
      if (!std::isfinite(c0)) {continue;}
      for (std::size_t b = 1; b <= m; ++b) {
        if (b == a) {continue;}
        const double c1 = mat(a, b);
        if (!std::isfinite(c1)) {continue;}
        for (std::size_t c = 1; c <= m; ++c) {
          if (c == a || c == b) {continue;}
          const double c2 = mat(b, c);
          if (!std::isfinite(c2)) {continue;}
          const double tot = c0 + c1 + c2;
          out.feasible = true;
          out.first_cost[a] = std::min(out.first_cost[a], tot);
          out.min_cost = std::min(out.min_cost, tot);
        }
      }
    }
  }
  return out;
}

[[noreturn]] void fail_topology(
  std::uint32_t mask, const std::string & reason, const CostMatrix & mat,
  std::size_t expected_h, std::size_t actual_h)
{
  std::cerr << "EXHAUSTIVE_COUNTEREXAMPLE mask=" << mask
            << " reason=" << reason
            << " expected_h=" << expected_h
            << " actual_h=" << actual_h << " matrix_edges=";
  for (std::size_t bit = 0; bit < kEdgeOrder.size(); ++bit) {
    const auto [source, target] = kEdgeOrder[bit];
    std::cerr << bit << ":" << source << "->" << target << "=";
    const double cost = mat(source, target);
    if (std::isfinite(cost)) {
      std::cerr << std::setprecision(17) << cost;
    } else {
      std::cerr << "UNREACHABLE";
    }
    if (bit + 1U != kEdgeOrder.size()) {std::cerr << ",";}
  }
  std::cerr << "\n";
  std::abort();
}

void require_topology(
  bool condition, std::uint32_t mask, const std::string & reason,
  const CostMatrix & mat, std::size_t expected_h, std::size_t actual_h)
{
  if (!condition) {fail_topology(mask, reason, mat, expected_h, actual_h);}
}

std::unique_ptr<TrackingDecisionOracle> rolling_oracle_for_matrix(
  const CostMatrix & costs, std::uint64_t decision_id,
  std::optional<Edge> untrusted_edge = std::nullopt,
  std::optional<Edge> unsubmitted_edge = std::nullopt)
{
  auto oracle = std::make_unique<TrackingDecisionOracle>();

  FrozenSourceIdentity identity;
  identity.run_id = 1U;
  identity.decision_id = decision_id;
  identity.freeze_id = 1U;
  identity.joint_snapshot_id = 1U;
  identity.candidate_pool_snapshot_id = 1U;
  identity.map_snapshot_id = 1U;
  identity.map_epoch = 1U;
  identity.candidate_session_id = "v68-exhaustive-session";
  identity.candidate_batch_id = 1U;
  identity.source_revision = std::string(40U, 'c');
  identity.planner = {"/compute_path_to_pose", "GridBased", true, "cfg", "v68-test", 1U};

  CandidatePoolBuildRequest request;
  request.candidate_pool_snapshot_id = 1U;
  request.map_frame_id = "map";
  request.map_geometry = {200U, 200U, 0.05, {-5.0, -5.0}, 0.0};
  request.robot_pose = {{0.0, 0.0}, 0.0, "map", 10, "synthetic", 1U};
  request.batch_metadata.source_kind = CandidateSourceKind::SYNTHETIC;
  request.batch_metadata.source_label = "traceable_v68_exhaustive_matrix";
  request.batch_metadata.schema_version = 1U;
  request.batch_metadata.source_revision = identity.source_revision;
  request.batch_metadata.session_id = identity.candidate_session_id;
  request.batch_metadata.batch_id = identity.candidate_batch_id;
  request.batch_metadata.parameter_fingerprint = 7U;
  request.batch_metadata.processing_mode = CandidateProcessingMode::NORMAL;
  request.batch_metadata.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
  request.max_candidates = 4U;
  request.parameter_version = 9U;
  request.unified_cost = {
    1.0, 0.0, 1.0, EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED, 0.0, 0.0, 1.0e-9};
  request.map_association.status = SourceAssociationStatus::NOT_VERIFIED;
  for (std::size_t i = 0; i < costs.candidate_count(); ++i) {
    CandidateInput candidate;
    candidate.source_index = i;
    candidate.source_id = "candidate_" + std::to_string(i + 1U);
    candidate.centroid = {static_cast<double>(i + 1U), 0.0};
    candidate.center_point = candidate.centroid;
    candidate.goal_point = candidate.centroid;
    candidate.frontier_size = 10;
    candidate.source_frame_id = "map";
    candidate.source_kind = CandidateSourceKind::SYNTHETIC;
    candidate.processing_mode = CandidateProcessingMode::NORMAL;
    candidate.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
    request.candidates.push_back(candidate);
  }
  const auto pool = build_candidate_pool_snapshot(request);
  assert(pool.status == CandidatePoolBuildStatus::VALID && pool.snapshot != nullptr);
  oracle->synthetic.set_initial_freeze(DecisionFreezeInput{identity, *pool.snapshot});

  const auto at = oracle->now();
  std::size_t query_index = 0U;
  for (const auto & [source, target] : kEdgeOrder) {
    if (source > costs.candidate_count() || target > costs.candidate_count()) {continue;}
    OracleQueryResponse response;
    response.state = OracleQueryState::COMPLETED;
    response.query_submitted = true;
    response.query_finished = true;
    response.contract_valid = true;
    response.identity_verified = true;
    response.source_identity = identity;
    response.query_id = source * 10U + target;
    response.verified_edge = Edge{source, target};
    response.verified_session_id = identity.candidate_session_id;
    response.verified_batch_id = identity.candidate_batch_id;
    response.verified_frame_id = "map";
    response.verified_epoch = identity.map_epoch;
    response.submitted_at = at + std::chrono::milliseconds(
      static_cast<std::chrono::milliseconds::rep>(2U * query_index));
    response.completed_at = response.submitted_at + std::chrono::milliseconds(1);
    response.cleanup = OracleCleanupStatus::CONFIRMED;
    const double cost = costs(source, target);
    if (unsubmitted_edge && source == unsubmitted_edge->source &&
      target == unsubmitted_edge->target)
    {
      response.state = OracleQueryState::NOT_SUBMITTED;
      response.query_submitted = false;
      response.query_finished = false;
      response.original_b3_status = OracleB3Status::TIMEOUT;
      response.failure_kind = OracleFailureKind::TIMEOUT;
      response.admission_kind = AdmissionKind::NO_RESULT;
      response.reason = "SYNTHETIC_QUERY_NOT_SUBMITTED";
    } else if (untrusted_edge && source == untrusted_edge->source &&
      target == untrusted_edge->target)
    {
      response.original_b3_status = OracleB3Status::FAILURE;
      response.failure_kind = OracleFailureKind::SERVICE_ERROR;
      response.admission_kind = AdmissionKind::NO_RESULT;
      response.reason = "SYNTHETIC_UNTRUSTED_FAILURE";
    } else if (std::isfinite(cost)) {
      response.original_b3_status = OracleB3Status::SUCCESS;
      response.failure_kind = OracleFailureKind::NONE;
      response.admission_kind = AdmissionKind::B3_CURRENT;
      response.admitted_cost = cost;
      response.physical_path_length_m = cost;
      response.reason = "SYNTHETIC_PLANNER_RESPONSE";
    } else {
      response.original_b3_status = OracleB3Status::FAILURE;
      response.failure_kind = OracleFailureKind::TRUSTED_EXPLICIT_UNREACHABLE;
      response.admission_kind = AdmissionKind::NO_RESULT;
      response.reason = "SYNTHETIC_TRUSTED_UNREACHABLE";
    }
    oracle->synthetic.enqueue_query(std::move(response));
    ++query_index;
  }
  return oracle;
}

void test_exhaustive_65536_topologies()
{
  std::size_t cnt_k3 = 0, cnt_k2 = 0, cnt_k1 = 0, cnt_inf = 0;
  std::size_t rolling_cases = 0;
  std::array<bool, 65536U> visited_masks{};

  for (std::uint32_t mask = 0; mask < 65536U; ++mask) {
    require_topology(!visited_masks[mask], mask, "DUPLICATE_MASK", CostMatrix(4U),
      0U, 0U);
    visited_masks[mask] = true;
    CostMatrix mat(4U, kInfinity);
    for (std::size_t bit = 0; bit < 16U; ++bit) {
      if ((mask >> bit) & 1U) {
        const auto [u, v] = kEdgeOrder[bit];
        mat(u, v) = deterministic_edge_weight(u, v);
      }
    }

    const OracleLayer o3 = enumerate_layer(mat, 4U, 3U);
    const OracleLayer o2 = enumerate_layer(mat, 4U, 2U);
    const OracleLayer o1 = enumerate_layer(mat, 4U, 1U);

    std::size_t expected_h = 0;
    const OracleLayer * expected_layer = nullptr;
    if (o3.feasible) {expected_h = 3; expected_layer = &o3; ++cnt_k3;}
    else if (o2.feasible) {expected_h = 2; expected_layer = &o2; ++cnt_k2;}
    else if (o1.feasible) {expected_h = 1; expected_layer = &o1; ++cnt_k1;}
    else {expected_h = 0; ++cnt_inf;}

    std::array<FirstTargetCompetition, 4U> fixed_layers;
    for (std::size_t h = 1U; h <= 3U; ++h) {
      fixed_layers[h] = compute_first_target_competition(mat, h);
      const OracleLayer expected_layer = h == 1U ? o1 : (h == 2U ? o2 : o3);
      require_topology(
        fixed_layers[h].has_exact_k_sequence == expected_layer.feasible,
        mask, "FIXED_LAYER_FEASIBILITY", mat, expected_h, h);
      assert(fixed_layers[h].costs.size() == 5U);
      {
        for (std::size_t first = 1U; first <= 4U; ++first) {
          require_topology(
            approx_eq(fixed_layers[h].costs[first], expected_layer.first_cost[first]),
            mask, "FIXED_LAYER_FIRST_COST", mat, expected_h, h);
        }
      }
    }

    auto oracle = rolling_oracle_for_matrix(mat, mask + 1U);
    DecisionCycleConfig config;
    config.horizon = 3U;
    config.query_budget = 16U;
    config.dp_budget = 32U;
    config.max_refreezes = 0U;
    config.full_plancost_rolling_decision = true;
    config.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DP_V1;
    const auto production = run_full_plancost_rolling_decision(*oracle, config, mask + 1U);
    ++rolling_cases;
    const bool production_matrix_bound =
      production.expected_relation_count == 16U &&
      production.resolved_relation_count == 16U &&
      production.submitted_q == 16U &&
      production.query_trace.size() == 16U;
    if (!production_matrix_bound) {
      std::cerr << "PRODUCTION_MATRIX_BINDING_DETAILS expected="
                << production.expected_relation_count
                << " resolved=" << production.resolved_relation_count
                << " submitted=" << production.submitted_q
                << " query_trace=" << production.query_trace.size()
                << " stop_reason=" << static_cast<int>(production.stop_reason)
                << " reason=" << production.reason << "\n";
    }
    require_topology(
      production_matrix_bound,
      mask, "PRODUCTION_MATRIX_BINDING", mat, expected_h, production.effective_horizon);

    require_topology(
      oracle->query_bindings.size() == kEdgeOrder.size(), mask, "QUERY_BINDING_COUNT",
      mat, expected_h, production.effective_horizon);
    for (std::size_t index = 0U; index < kEdgeOrder.size(); ++index) {
      const auto & binding = oracle->query_bindings[index];
      const auto [source, target] = kEdgeOrder[index];
      require_topology(
        binding.requested_edge.source == source && binding.requested_edge.target == target &&
        binding.verified_edge.source == source && binding.verified_edge.target == target &&
        binding.response_query_id == source * 10U + target &&
        binding.requested_decision_id == mask + 1U &&
        binding.response_identity.decision_id == mask + 1U &&
        binding.response_identity.candidate_session_id == "v68-exhaustive-session" &&
        binding.response_identity.candidate_batch_id == 1U,
        mask, "QUERY_RESPONSE_IDENTITY_BINDING", mat, expected_h,
        production.effective_horizon);
      const double edge_cost = mat(source, target);
      if (std::isfinite(edge_cost)) {
        require_topology(
          binding.response_state == OracleQueryState::COMPLETED &&
          binding.response_submitted && binding.response_finished &&
          binding.response_contract_valid &&
          binding.response_cleanup == OracleCleanupStatus::CONFIRMED &&
          binding.response_b3_status == OracleB3Status::SUCCESS &&
          binding.response_failure_kind == OracleFailureKind::NONE &&
          binding.response_admission_kind == AdmissionKind::B3_CURRENT &&
          binding.response_admitted_cost.has_value() &&
          approx_eq(*binding.response_admitted_cost, edge_cost),
          mask, "PLANNED_RESPONSE_NOT_BOUND_TO_REQUEST", mat, expected_h,
          production.effective_horizon);
      } else {
        require_topology(
          binding.response_state == OracleQueryState::COMPLETED &&
          binding.response_submitted && binding.response_finished &&
          binding.response_contract_valid &&
          binding.response_cleanup == OracleCleanupStatus::CONFIRMED &&
          binding.response_b3_status == OracleB3Status::FAILURE &&
          binding.response_failure_kind == OracleFailureKind::TRUSTED_EXPLICIT_UNREACHABLE &&
          binding.response_admission_kind == AdmissionKind::NO_RESULT &&
          !binding.response_admitted_cost.has_value(),
          mask, "UNREACHABLE_RESPONSE_NOT_TRUSTED_OR_COSTLESS", mat, expected_h,
          production.effective_horizon);
      }
    }

    std::array<bool, 16U> seen_edges{};
    // Rolling trace does not export timestamps. Bind each observation to the
    // transport where the synthetic submission and completion actually occur.
    for (std::size_t j = 0; j < production.query_trace.size(); ++j) {
      const auto & trace = production.query_trace[j];
      const auto & call = oracle->query_bindings.at(j);
      require_topology(
        trace.submitted && trace.admission_accepted &&
        trace.edge.source == call.requested_edge.source &&
        trace.edge.target == call.requested_edge.target &&
        call.requested_at <= call.submitted_at && call.completed_at >= call.submitted_at &&
        (!j || call.submitted_at > oracle->query_bindings[j-1].completed_at) &&
        (!trace.submitted_at || *trace.submitted_at == call.submitted_at) &&
        (!trace.completed_at || *trace.completed_at == call.completed_at),
        mask, "QUERY_TRANSPORT_TIMES_OR_BINDING", mat, expected_h,
        production.effective_horizon);
      std::size_t bit = kEdgeOrder.size();
      for (std::size_t i = 0; i < kEdgeOrder.size(); ++i) {
        if (trace.edge.source == kEdgeOrder[i].first &&
          trace.edge.target == kEdgeOrder[i].second)
        {
          bit = i;
          break;
        }
      }
      require_topology(bit < kEdgeOrder.size(), mask, "UNEXPECTED_QUERY_EDGE", mat,
        expected_h, production.effective_horizon);
      require_topology(!seen_edges[bit], mask, "DUPLICATE_QUERY_EDGE", mat,
        expected_h, production.effective_horizon);
      seen_edges[bit] = true;
      const double cost = mat(trace.edge.source, trace.edge.target);
      if (std::isfinite(cost)) {
        require_topology(
          trace.physical_path_length_m.has_value() &&
          approx_eq(*trace.physical_path_length_m, cost) &&
          trace.original_b3_status == OracleB3Status::SUCCESS,
          mask, "PRODUCTION_PLANNED_EDGE_MISMATCH", mat, expected_h,
          production.effective_horizon);
      } else {
        require_topology(
          !trace.physical_path_length_m.has_value() &&
          trace.original_b3_status == OracleB3Status::FAILURE &&
          trace.admission_kind == AdmissionKind::NO_RESULT,
          mask, "PRODUCTION_UNREACHABLE_EDGE_MISMATCH", mat, expected_h,
          production.effective_horizon);
      }
    }
    require_topology(
      std::all_of(seen_edges.begin(), seen_edges.end(), [](bool visited) {return visited;}),
      mask, "MISSING_QUERY_EDGE", mat, expected_h, production.effective_horizon);

    const std::size_t expected_attempts = expected_h == 0U ? 3U : 4U - expected_h;
    require_topology(
      production.horizon_attempts.size() == expected_attempts,
      mask, "HORIZON_ATTEMPT_COUNT", mat, expected_h, production.effective_horizon);
    for (std::size_t index = 0; index < production.horizon_attempts.size(); ++index) {
      const auto & attempt = production.horizon_attempts[index];
      const std::size_t horizon = 3U - index;
      const OracleLayer expected_layer = horizon == 1U ? o1 : (horizon == 2U ? o2 : o3);
      require_topology(
        attempt.horizon == horizon && attempt.feasible == expected_layer.feasible &&
        attempt.first_target_costs.size() == 4U,
        mask, "PRODUCTION_HORIZON_ATTEMPT", mat, expected_h, production.effective_horizon);
      for (std::size_t first = 1U; first <= 4U; ++first) {
        require_topology(
          approx_eq(attempt.first_target_costs[first - 1U], expected_layer.first_cost[first]),
          mask, "PRODUCTION_ATTEMPT_FIRST_COST", mat, expected_h, production.effective_horizon);
      }
    }

    const std::size_t production_h =
      production.selection_status == DecisionSelectionStatus::ONLINE_SELECTED ?
      production.effective_horizon : 0U;
    require_topology(production_h == expected_h, mask, "ROLLING_HORIZON", mat,
      expected_h, production_h);
    if (expected_h > 0) {
      require_topology(
        production.selection_status == DecisionSelectionStatus::ONLINE_SELECTED &&
        production.selected_first.has_value() &&
        production.selected_sequence.size() == expected_h,
        mask, "ROLLING_SELECTION_MISSING", mat, expected_h, production_h);
      double seq_cost = 0.0;
      std::size_t prev = 0;
      std::array<bool, 5> seen{false, false, false, false, false};
      for (std::size_t node : production.selected_sequence) {
        require_topology(node >= 1 && node <= 4 && !seen[node], mask,
          "ROLLING_SEQUENCE_INVALID", mat, expected_h, production_h);
        seen[node] = true;
        const double w = mat(prev, node);
        require_topology(std::isfinite(w), mask, "ROLLING_SEQUENCE_UNREACHABLE", mat,
          expected_h, production_h);
        seq_cost += w;
        prev = node;
      }
      require_topology(approx_eq(seq_cost, expected_layer->min_cost), mask,
        "ROLLING_SEQUENCE_COST", mat, expected_h, production_h);
      require_topology(
        production.selected_first == std::optional<std::size_t>(
          production.selected_sequence.front()),
        mask, "ROLLING_FIRST_TARGET", mat, expected_h, production_h);
    } else {
      require_topology(
        production.selection_status == DecisionSelectionStatus::NO_VALID_DECISION &&
        production.full_plancost_status ==
          std::optional<FullPlancostDecisionStatus>(FullPlancostDecisionStatus::NO_SAFE_TARGET) &&
        !production.selected_first.has_value() && production.selected_sequence.empty(),
        mask, "ROLLING_NO_SOLUTION", mat, expected_h, production_h);
    }
  }

  assert(std::all_of(visited_masks.begin(), visited_masks.end(), [](bool visited) {return visited;}));
  assert(cnt_k3 + cnt_k2 + cnt_k1 + cnt_inf == 65536U);
  assert(cnt_inf == 4096U && cnt_k3 == 53954U && cnt_k2 == 5021U && cnt_k1 == 2465U);
  assert(rolling_cases == 65536U);

  std::cout << "EXHAUSTIVE_65536_PASS: k3=" << cnt_k3
            << " k2=" << cnt_k2 << " k1=" << cnt_k1 << " inf=" << cnt_inf
            << " production_rolling=" << rolling_cases << "\n";

  if (const char * out_path = std::getenv("TAG_CH2_V6_8_EXHAUSTIVE_OUT")) {
    std::ofstream f(out_path);
    f << "{\n"
      << "  \"total_topologies\": 65536,\n"
      << "  \"solved_horizon_3\": " << cnt_k3 << ",\n"
      << "  \"recovered_horizon_2\": " << cnt_k2 << ",\n"
      << "  \"recovered_horizon_1\": " << cnt_k1 << ",\n"
      << "  \"all_infeasible\": " << cnt_inf << ",\n"
      << "  \"production_rolling_cases\": " << rolling_cases << ",\n"
      << "  \"unique_masks_visited\": " << visited_masks.size() << ",\n"
      << "  \"production_epsilon\": 1e-9,\n"
      << "  \"edge_order\": \"0-3=0->1,0->2,0->3,0->4;4-15=1->2,1->3,1->4,2->1,2->3,2->4,3->1,3->2,3->4,4->1,4->2,4->3\",\n"
      << "  \"edge_weight_formula\": \"1 + 0.37*u + 0.71*v + 0.13*((5*u+3*v)%7)\",\n"
      << "  \"first_counterexample\": null,\n"
      << "  \"all_infeasible_equals_4096\": true,\n"
      << "  \"sum_equals_65536\": true,\n"
      << "  \"failures\": 0\n"
      << "}\n";
  }
}

void test_untrusted_and_unsubmitted_relations_block_decision()
{
  CostMatrix complete_matrix(4U, 1.0);
  for (std::size_t node = 1U; node <= 4U; ++node) {
    complete_matrix(node, node) = kInfinity;
  }
  const Edge untrusted_edge{0U, 1U};
  auto untrusted_oracle = rolling_oracle_for_matrix(
    complete_matrix, 100001U, untrusted_edge);
  DecisionCycleConfig config;
  config.horizon = 3U;
  config.query_budget = 16U;
  config.max_refreezes = 0U;
  config.full_plancost_rolling_decision = true;
  config.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DP_V1;
  const auto untrusted = run_full_plancost_rolling_decision(
    *untrusted_oracle, config, 100001U);
  assert(untrusted.full_plancost_status ==
    std::optional<FullPlancostDecisionStatus>(
      FullPlancostDecisionStatus::PARTIAL_MATRIX_UNUSABLE));
  assert(untrusted.reason.find("PARTIAL_MATRIX_UNUSABLE:UNKNOWN_RELATION") !=
    std::string::npos);
  assert(!untrusted.selected_first.has_value() && untrusted.selected_sequence.empty());
  assert(untrusted.query_trace.size() == kEdgeOrder.size());
  const auto untrusted_trace = std::find_if(
    untrusted.query_trace.begin(), untrusted.query_trace.end(),
    [&untrusted_edge](const QueryTraceEntry & trace) {
      return trace.edge.source == untrusted_edge.source &&
             trace.edge.target == untrusted_edge.target;
    });
  assert(untrusted_trace != untrusted.query_trace.end());
  assert(!untrusted_trace->physical_path_length_m.has_value());
  const auto untrusted_response = std::find_if(
    untrusted_oracle->query_bindings.begin(), untrusted_oracle->query_bindings.end(),
    [&untrusted_edge](const QueryBinding & binding) {
      return binding.requested_edge.source == untrusted_edge.source &&
             binding.requested_edge.target == untrusted_edge.target;
    });
  assert(untrusted_response != untrusted_oracle->query_bindings.end());
  assert(untrusted_response->response_submitted && untrusted_response->response_finished);
  assert(untrusted_response->response_failure_kind == OracleFailureKind::SERVICE_ERROR);
  assert(untrusted_response->response_admission_kind == AdmissionKind::NO_RESULT);
  assert(!untrusted_response->response_admitted_cost.has_value());

  const Edge unsubmitted_edge{0U, 1U};
  auto unsubmitted_oracle = rolling_oracle_for_matrix(
    complete_matrix, 100002U, std::nullopt, unsubmitted_edge);
  const auto unsubmitted = run_full_plancost_rolling_decision(
    *unsubmitted_oracle, config, 100002U);
  assert(unsubmitted.full_plancost_status ==
    std::optional<FullPlancostDecisionStatus>(
      FullPlancostDecisionStatus::PARTIAL_MATRIX_UNUSABLE));
  assert(unsubmitted.reason.find("PARTIAL_MATRIX_UNUSABLE:UNKNOWN_RELATION") !=
    std::string::npos);
  assert(!unsubmitted.selected_first.has_value() && unsubmitted.selected_sequence.empty());
  const auto unsubmitted_trace = std::find_if(
    unsubmitted.query_trace.begin(), unsubmitted.query_trace.end(),
    [&unsubmitted_edge](const QueryTraceEntry & trace) {
      return trace.edge.source == unsubmitted_edge.source &&
             trace.edge.target == unsubmitted_edge.target;
    });
  assert(unsubmitted_trace != unsubmitted.query_trace.end());
  assert(!unsubmitted_trace->submitted);
  assert(!unsubmitted_trace->physical_path_length_m.has_value());
  const auto unsubmitted_response = std::find_if(
    unsubmitted_oracle->query_bindings.begin(), unsubmitted_oracle->query_bindings.end(),
    [&unsubmitted_edge](const QueryBinding & binding) {
      return binding.requested_edge.source == unsubmitted_edge.source &&
             binding.requested_edge.target == unsubmitted_edge.target;
    });
  assert(unsubmitted_response != unsubmitted_oracle->query_bindings.end());
  assert(!unsubmitted_response->response_submitted && !unsubmitted_response->response_finished);
  assert(unsubmitted_response->response_failure_kind == OracleFailureKind::TIMEOUT);
  assert(unsubmitted_response->response_admission_kind == AdmissionKind::NO_RESULT);
  assert(!unsubmitted_response->response_admitted_cost.has_value());
}

void test_rolling_boundaries()
{
  DecisionCycleConfig config;
  config.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DP_V1;
  config.full_plancost_rolling_decision = true;
  for (const auto m : {1U, 2U, 4U}) {
    for (const auto k : {1U, 2U, 3U}) {
      config.horizon = k;
      auto oracle = rolling_oracle_for_matrix(CostMatrix(m, 0.0), 7U);
      const auto r = run_full_plancost_rolling_decision(*oracle, config, 7U);
      assert(r.selected_first == 1U && r.effective_horizon == std::min(m, k));
      assert(r.horizon_clamped_by_candidate_count == (m < k));
      assert(!r.horizon_shortened_by_infeasibility && r.horizon_attempts.size() == 1);
      assert(r.horizon_attempts.front().minimum_cost == 0 && r.submitted_q == m*m);
      for (std::size_t i = 0; i < r.selected_sequence.size(); ++i) {
        assert(r.selected_sequence[i] == i + 1);
      }
    }
  }
  using Fault = TrackingDecisionOracle::Fault;
  for (int i=0; i<5; ++i) {
    auto oracle = rolling_oracle_for_matrix(CostMatrix(4U, 2.0), 8U);
    config.decision_deadline.reset();
    if (i == 0) {oracle->fault = Fault::IDENTITY;}
    if (i == 1) {oracle->fault = Fault::STALE;}
    if (i == 2) {oracle->fault = Fault::MISSING;}
    if (i == 3) {oracle->synthetic.set_stop_requested(true);}
    if (i == 4) {config.decision_deadline = oracle->now()+std::chrono::milliseconds(1);}
    const auto r = run_full_plancost_rolling_decision(*oracle, config, 8U);
    assert(!r.selected_first && r.horizon_attempts.empty() && r.selected_sequence.empty());
    const char * reasons[] = {"PLANNER_RESULT_IDENTITY_MISMATCH","MAP_REBUILD_REQUIRED",
      "UNKNOWN_RELATION","DECISION_DEADLINE_OR_STOP_EXCEEDED","DECISION_DEADLINE_OR_STOP_EXCEEDED"};
    assert(r.reason.find(reasons[i]) != std::string::npos);
    if (i >= 3) {assert(r.submitted_q == (i == 3 ? 0U : 1U));}
  }
  FullPlancostInput empty;
  empty.session_id = "test";
  empty.batch_id = 1;
  empty.source_revision = std::string(40,'a');
  empty.frame_id = "map";
  bool rejected = false;
  try {
    run_full_plancost(empty, FullPlancostConfig{}, [](auto, auto, const auto &) {
        std::abort();
        return FullPlancostRelationResult{};
      });
  } catch (const std::invalid_argument & e) {
    rejected = std::string(e.what()) == "invalid FULL_PLANCOST input or configuration";
  }
  assert(rejected);
}

void test_edge_cases_ties_zero_length_and_small_m()
{
  const double negative_infinity = -std::numeric_limits<double>::infinity();
  const double not_a_number = std::numeric_limits<double>::quiet_NaN();
  assert(approx_eq(kInfinity, kInfinity));
  assert(!approx_eq(kInfinity, negative_infinity));
  assert(!approx_eq(negative_infinity, negative_infinity));
  assert(!approx_eq(not_a_number, not_a_number));

  // Equal-weight ties & valid zero-length edge
  CostMatrix zero_mat(3U, kInfinity);
  zero_mat(0, 1) = 0.0; zero_mat(0, 2) = 0.0; zero_mat(0, 3) = 2.0;
  zero_mat(1, 2) = 0.0; zero_mat(2, 3) = 0.0;
  const auto r0 = compute_first_target_competition(zero_mat, 3U);
  assert(r0.has_exact_k_sequence && approx_eq(r0.costs[r0.selected_first], 0.0));

  // M=1 count clamping
  CostMatrix m1(1U, kInfinity);
  m1(0, 1) = 3.5;
  const auto r1 = compute_first_target_competition(m1, 1U);
  assert(r1.has_exact_k_sequence && approx_eq(r1.costs[r1.selected_first], 3.5));

  // M=2 count clamping
  CostMatrix m2(2U, kInfinity);
  m2(0, 1) = 2.0; m2(0, 2) = 4.0; m2(1, 2) = 1.5;
  const auto r2 = compute_first_target_competition(m2, 2U);
  assert(r2.has_exact_k_sequence && approx_eq(r2.costs[r2.selected_first], 3.5));

  CostMatrix epsilon_mat(2U, kInfinity);
  epsilon_mat(0U, 1U) = 1.0;
  epsilon_mat(1U, 2U) = 1.0 + 5.0e-10;
  epsilon_mat(0U, 2U) = 1.0;
  epsilon_mat(2U, 1U) = 1.0;
  const auto production_epsilon = compute_first_target_competition(epsilon_mat, 2U);
  const auto historical_epsilon = compute_first_target_competition(epsilon_mat, 2U, 1.0e-12);
  assert(production_epsilon.selected_first == 1U);
  assert(historical_epsilon.selected_first == 2U);
  assert(production_epsilon.costs[1U] > historical_epsilon.costs[2U]);
}

void test_a2_four_mode_differentiation()
{
  // Construct a matrix where all 4 modes {DP_ONLY, DA, DIRECTION, JOINT} are exercised and
  // pairwise distinguishable across 2 cases:
  // Case 1: P=1 (min fixed=10.0), A=2 (highest DA, poor dir), D=3 (highest dir, poor DA), J=2 or 3
  // Case 2: direction flips DA vs J (like Run 86815 D9)
  CostMatrix mat(3U, kInfinity);
  // Direct distances: 0->1: 6.0, 0->2: 4.0, 0->3: 5.0
  mat(0, 1) = 6.0; mat(0, 2) = 4.0; mat(0, 3) = 5.0;
  // Inter distances: make node 2 have high mean_ref (9.0 -> DA=+5.0), node 3 low mean_ref (4.0 -> DA=-1.0), node 1 medium (6.0 -> DA=0.0)
  mat(1, 2) = 6.0; mat(1, 3) = 6.0;
  mat(2, 1) = 9.0; mat(2, 3) = 9.0;
  mat(3, 1) = 4.0; mat(3, 2) = 4.0;

  std::vector<Point2d> pts = {
    {0.0, 0.0},   // robot heading = 0 rad (+x)
    {0.0, 6.0},   // cand 1: cos = 0.0
    {-4.0, 0.0},  // cand 2: cos = -1.0 (behind robot)
    {5.0, 0.0},   // cand 3: cos = +1.0 (straight ahead)
  };
  std::vector<double> fixed = {kInfinity, 10.0, 10.5, 10.8};  // all within 10% of 10.0
  DistanceOrientationConfig cfg{0.10, 0.20};

  const auto rp = evaluate_distance_orientation(mat, mat, pts, fixed, 0.0, true, cfg, DistanceReferenceMode::FRONTIER_PROXY, FirstGoalFusionMode::DP_ONLY);
  const auto ra = evaluate_distance_orientation(mat, mat, pts, fixed, 0.0, true, cfg, DistanceReferenceMode::FRONTIER_PROXY, FirstGoalFusionMode::DISTANCE_ADVANTAGE);
  const auto rd = evaluate_distance_orientation(mat, mat, pts, fixed, 0.0, true, cfg, DistanceReferenceMode::FRONTIER_PROXY, FirstGoalFusionMode::DIRECTION_ONLY);
  const auto rj = evaluate_distance_orientation(mat, mat, pts, fixed, 0.0, true, cfg, DistanceReferenceMode::FRONTIER_PROXY, FirstGoalFusionMode::DISTANCE_AND_DIRECTION);

  assert(rp.feasible && rp.selected_first == 1U);  // P picks min fixed cost (10.0)
  assert(ra.feasible && ra.selected_first == 2U);  // A picks max DA (+5/6)
  assert(rd.feasible && rd.selected_first == 3U);  // D picks max dir (+1.0)
  assert(rj.feasible && rj.selected_first == 2U);  // J: cand 2 (+5/6 - 0.20 = +0.633) > cand 3 (-1/6 + 0.20 = +0.033)

  // Case 2: Direction flips A vs J (close DA, strong dir difference)
  CostMatrix mat2(2U, kInfinity);
  mat2(0, 1) = 4.0; mat2(0, 2) = 4.2;
  mat2(1, 2) = 5.0; mat2(2, 1) = 5.0;
  std::vector<Point2d> pts2 = {{0.0, 0.0}, {-4.0, 0.0}, {4.2, 0.0}};
  std::vector<double> fixed2 = {kInfinity, 10.0, 10.2};
  const auto ra2 = evaluate_distance_orientation(mat2, mat2, pts2, fixed2, 0.0, true, cfg, DistanceReferenceMode::FRONTIER_PROXY, FirstGoalFusionMode::DISTANCE_ADVANTAGE);
  const auto rj2 = evaluate_distance_orientation(mat2, mat2, pts2, fixed2, 0.0, true, cfg, DistanceReferenceMode::FRONTIER_PROXY, FirstGoalFusionMode::DISTANCE_AND_DIRECTION);
  assert(ra2.selected_first == 1U);  // DA favors 1 (+1.0/4.2 = +0.238 vs +0.8/4.2 = +0.190)
  assert(rj2.selected_first == 2U);  // Joint favors 2 (+0.190 + 0.20 = +0.390 vs +0.238 - 0.20 = +0.038)

  // Case 3: Invalid heading -> neutral direction (J == A), out-of-band high-score candidate excluded
  std::vector<double> fixed3 = {kInfinity, 10.0, 12.0, 10.5};  // cand 2 (12.0 > 11.0) is out of 10% band!
  const auto rj3 = evaluate_distance_orientation(mat, mat, pts, fixed3, 0.0, false, cfg, DistanceReferenceMode::FRONTIER_PROXY, FirstGoalFusionMode::DISTANCE_AND_DIRECTION);
  assert(rj3.feasible && rj3.selected_first == 1U);  // cand 2 excluded despite highest DA!

  std::cout << "A2_FOUR_MODE_DIFFERENTIATION_PASS\n";
}

}  // namespace

int main()
{
  test_rolling_boundaries();
  test_exhaustive_65536_topologies();
  test_untrusted_and_unsubmitted_relations_block_decision();
  test_edge_cases_ties_zero_length_and_small_m();
  test_a2_four_mode_differentiation();
  return 0;
}
