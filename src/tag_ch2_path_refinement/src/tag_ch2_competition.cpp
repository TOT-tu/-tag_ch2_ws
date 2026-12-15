#include "tag_ch2_path_refinement/tag_ch2_competition.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace tag_ch2
{

namespace
{

double safe_add(double lhs, double rhs)
{
  return (std::isfinite(lhs) && std::isfinite(rhs)) ? lhs + rhs : kInfinity;
}

void validate_problem(const CostMatrix & costs, std::size_t horizon)
{
  if (costs.candidate_count() > 63U) {
    throw std::invalid_argument("at most 63 candidates are supported by the exact DP");
  }
  if (horizon > costs.candidate_count()) {
    return;
  }
  for (std::size_t source = 0; source < costs.node_count(); ++source) {
    for (std::size_t target = 0; target < costs.node_count(); ++target) {
      const double value = costs(source, target);
      if (std::isnan(value) || value < 0.0) {
        throw std::invalid_argument("costs must be non-negative numbers or infinity");
      }
    }
  }
}

struct DpKey
{
  std::uint64_t mask{};
  std::size_t current{};
  std::size_t remaining{};

  bool operator<(const DpKey & other) const
  {
    return std::tie(mask, current, remaining) <
           std::tie(other.mask, other.current, other.remaining);
  }
};

class ReverseSolver
{
public:
  explicit ReverseSolver(const CostMatrix & costs) : costs_(costs) {}

  double value(std::uint64_t mask, std::size_t current, std::size_t remaining)
  {
    if (remaining == 0U) {
      return 0.0;
    }
    const DpKey key{mask, current, remaining};
    const auto found = memo_.find(key);
    if (found != memo_.end()) {
      return found->second;
    }
    double best = kInfinity;
    for (std::size_t next = 1U; next <= costs_.candidate_count(); ++next) {
      const std::uint64_t bit = std::uint64_t{1} << (next - 1U);
      if ((mask & bit) != 0U) {
        continue;
      }
      best = std::min(best, safe_add(
          costs_(current, next), value(mask | bit, next, remaining - 1U)));
    }
    memo_[key] = best;
    return best;
  }

  std::vector<std::size_t> reconstruct(
    std::size_t first, std::size_t horizon, double epsilon)
  {
    std::vector<std::size_t> sequence;
    if (horizon == 0U || first == 0U) {
      return sequence;
    }
    sequence.push_back(first);
    std::uint64_t mask = std::uint64_t{1} << (first - 1U);
    std::size_t current = first;
    std::size_t remaining = horizon - 1U;
    while (remaining > 0U) {
      const double optimum = value(mask, current, remaining);
      std::size_t chosen = 0U;
      for (std::size_t next = 1U; next <= costs_.candidate_count(); ++next) {
        const std::uint64_t bit = std::uint64_t{1} << (next - 1U);
        if ((mask & bit) != 0U) {
          continue;
        }
        const double candidate = safe_add(
          costs_(current, next), value(mask | bit, next, remaining - 1U));
        if (approximately_equal(candidate, optimum, epsilon)) {
          chosen = next;
          break;
        }
      }
      if (chosen == 0U) {
        return {};
      }
      sequence.push_back(chosen);
      mask |= std::uint64_t{1} << (chosen - 1U);
      current = chosen;
      --remaining;
    }
    return sequence;
  }

private:
  const CostMatrix & costs_;
  std::map<DpKey, double> memo_;
};

struct EnvelopePair
{
  double avoid{kInfinity};
  double use{kInfinity};
};

class EnvelopeSolver
{
public:
  EnvelopeSolver(const CostMatrix & costs, Edge edge) : costs_(costs), edge_(edge) {}

  EnvelopePair value(std::uint64_t mask, std::size_t current, std::size_t remaining)
  {
    if (remaining == 0U) {
      return {0.0, kInfinity};
    }
    const DpKey key{mask, current, remaining};
    const auto found = memo_.find(key);
    if (found != memo_.end()) {
      return found->second;
    }
    EnvelopePair best;
    for (std::size_t next = 1U; next <= costs_.candidate_count(); ++next) {
      const std::uint64_t bit = std::uint64_t{1} << (next - 1U);
      if ((mask & bit) != 0U) {
        continue;
      }
      const double transition = costs_(current, next);
      const EnvelopePair child = value(mask | bit, next, remaining - 1U);
      if (current == edge_.source && next == edge_.target) {
        best.use = std::min(best.use, safe_add(transition, std::min(child.avoid, child.use)));
      } else {
        best.avoid = std::min(best.avoid, safe_add(transition, child.avoid));
        best.use = std::min(best.use, safe_add(transition, child.use));
      }
    }
    memo_[key] = best;
    return best;
  }

private:
  const CostMatrix & costs_;
  Edge edge_;
  std::map<DpKey, EnvelopePair> memo_;
};

struct Line
{
  double intercept{kInfinity};
  double slope{0.0};
};

double breakpoint(const EdgeCostEnvelope & envelope)
{
  if (std::isfinite(envelope.avoiding_edge) && std::isfinite(envelope.using_edge_at_zero)) {
    return envelope.avoiding_edge - envelope.using_edge_at_zero;
  }
  return kInfinity;
}

Line active_line(const EdgeCostEnvelope & envelope, double sample)
{
  const double use_value = std::isfinite(envelope.using_edge_at_zero) ?
    envelope.using_edge_at_zero + sample : kInfinity;
  if (use_value < envelope.avoiding_edge) {
    return {envelope.using_edge_at_zero, 1.0};
  }
  return {envelope.avoiding_edge, 0.0};
}

struct Crossing
{
  bool ever_tied{false};
  bool strict_after{false};
  double critical{kInfinity};
};

Crossing analyze_crossing(
  const EdgeCostEnvelope & incumbent,
  const EdgeCostEnvelope & competitor,
  double epsilon)
{
  std::vector<double> boundaries{0.0};
  for (const double point : {breakpoint(incumbent), breakpoint(competitor)}) {
    if (std::isfinite(point) && point > epsilon) {
      boundaries.push_back(point);
    }
  }
  std::sort(boundaries.begin(), boundaries.end());
  boundaries.erase(std::unique(boundaries.begin(), boundaries.end(),
      [epsilon](double lhs, double rhs) {return std::abs(lhs - rhs) <= epsilon;}),
    boundaries.end());

  Crossing result;
  double tie_start = kInfinity;
  for (std::size_t index = 0; index < boundaries.size(); ++index) {
    const double left = boundaries[index];
    const double right = index + 1U < boundaries.size() ? boundaries[index + 1U] : kInfinity;
    const double sample = std::isfinite(right) ? (left + right) * 0.5 : left + 1.0;
    const Line incumbent_line = active_line(incumbent, sample);
    const Line competitor_line = active_line(competitor, sample);
    if (!std::isfinite(incumbent_line.intercept) || !std::isfinite(competitor_line.intercept)) {
      continue;
    }
    const double intercept = competitor_line.intercept - incumbent_line.intercept;
    const double slope = competitor_line.slope - incumbent_line.slope;
    const double at_left = intercept + slope * left;

    if (std::abs(at_left) <= epsilon) {
      result.ever_tied = true;
      tie_start = std::min(tie_start, left);
    }
    if (std::abs(slope) <= epsilon) {
      if (std::abs(at_left) <= epsilon) {
        result.ever_tied = true;
        tie_start = std::min(tie_start, left);
      }
      continue;
    }

    const double root = -intercept / slope;
    const bool in_interval = root >= left - epsilon &&
      (!std::isfinite(right) || root <= right + epsilon);
    if (in_interval && root >= -epsilon) {
      result.ever_tied = true;
      tie_start = std::min(tie_start, std::max(0.0, root));
    }
    if (slope < 0.0 && in_interval) {
      const double threshold = std::max(0.0, root);
      const bool room_after = !std::isfinite(right) || threshold < right - epsilon;
      if (room_after) {
        result.strict_after = true;
        result.critical = std::isfinite(tie_start) ? tie_start : threshold;
        return result;
      }
    }
  }
  return result;
}

}  // namespace

double EdgeCostEnvelope::value(double nonnegative_delta) const
{
  if (nonnegative_delta < 0.0) {
    throw std::invalid_argument("edge-cost perturbation must be non-negative");
  }
  const double using_value = std::isfinite(using_edge_at_zero) ?
    using_edge_at_zero + nonnegative_delta : kInfinity;
  return std::min(avoiding_edge, using_value);
}

FirstTargetCompetition compute_first_target_competition(
  const CostMatrix & costs, std::size_t horizon, double epsilon)
{
  validate_problem(costs, horizon);
  FirstTargetCompetition result;
  result.provenance.planning_horizon = horizon;
  result.costs.assign(costs.candidate_count() + 1U, kInfinity);
  if (horizon == 0U || horizon > costs.candidate_count()) {
    return result;
  }

  ReverseSolver solver(costs);
  double best = kInfinity;
  for (std::size_t first = 1U; first <= costs.candidate_count(); ++first) {
    const std::uint64_t mask = std::uint64_t{1} << (first - 1U);
    result.costs[first] = safe_add(costs(0U, first), solver.value(mask, first, horizon - 1U));
    best = std::min(best, result.costs[first]);
  }
  if (!std::isfinite(best)) {
    return result;
  }
  result.has_exact_k_sequence = true;
  for (std::size_t first = 1U; first <= costs.candidate_count(); ++first) {
    if (approximately_equal(result.costs[first], best, epsilon)) {
      result.tied_first_targets.push_back(first);
    }
  }
  result.selected_first = result.tied_first_targets.front();
  result.incumbent_cost = result.costs[result.selected_first];
  result.selected_sequence = solver.reconstruct(result.selected_first, horizon, epsilon);

  // The strongest competitor is the least-cost finite first target other than
  // the deterministic incumbent.  Approximate ties use candidate ID as the
  // stable secondary key, matching the existing first-target tie policy.
  std::size_t competitor = 0U;
  double competitor_cost = kInfinity;
  for (std::size_t first = 1U; first <= costs.candidate_count(); ++first) {
    if (first == result.selected_first || !std::isfinite(result.costs[first])) {
      continue;
    }
    if (!std::isfinite(competitor_cost) || result.costs[first] < competitor_cost - epsilon ||
      (approximately_equal(result.costs[first], competitor_cost, epsilon) && first < competitor))
    {
      competitor = first;
      competitor_cost = result.costs[first];
    }
  }
  if (competitor != 0U) {
    result.competitor_first = competitor;
    result.competitor_cost = competitor_cost;
    result.competition_gap = competitor_cost - result.incumbent_cost;
    result.competitor_sequence = solver.reconstruct(competitor, horizon, epsilon);
  }
  return result;
}

namespace
{

std::vector<Edge> sequence_edges(const std::vector<std::size_t> & sequence)
{
  std::vector<Edge> edges;
  if (sequence.empty()) {
    return edges;
  }
  edges.reserve(sequence.size());
  std::size_t source = 0U;
  for (const auto target : sequence) {
    if (target == 0U) {
      return {};
    }
    const Edge edge{source, target};
    if (edge.source == edge.target) {
      return {};
    }
    if (std::find(edges.begin(), edges.end(), edge) != edges.end()) {
      return {};
    }
    edges.push_back(edge);
    source = target;
  }
  return edges;
}

}  // namespace

CompetitionRelationClassification classify_competition_relations(
  const FirstTargetCompetition & competition)
{
  const auto incumbent_edges = sequence_edges(competition.selected_sequence);
  const auto competitor_edges = sequence_edges(competition.competitor_sequence);
  CompetitionRelationClassification result;
  for (const auto & edge : incumbent_edges) {
    if (std::find(competitor_edges.begin(), competitor_edges.end(), edge) == competitor_edges.end()) {
      result.incumbent_only.push_back(edge);
    } else {
      result.shared.push_back(edge);
    }
  }
  for (const auto & edge : competitor_edges) {
    if (std::find(incumbent_edges.begin(), incumbent_edges.end(), edge) == incumbent_edges.end()) {
      result.competitor_only.push_back(edge);
    }
  }
  return result;
}

void attach_competition_provenance(
  FirstTargetCompetition & competition,
  std::uint64_t freeze_id,
  std::uint64_t matrix_revision,
  std::string candidate_mapping_identity,
  std::size_t planning_horizon,
  std::string unified_cost_profile)
{
  competition.provenance.attached = true;
  competition.provenance.freeze_id = freeze_id;
  competition.provenance.matrix_revision = matrix_revision;
  competition.provenance.candidate_mapping_identity = std::move(candidate_mapping_identity);
  competition.provenance.planning_horizon = planning_horizon;
  competition.provenance.unified_cost_profile = std::move(unified_cost_profile);
}

double compute_fixed_first_cost_forward(
  const CostMatrix & costs, std::size_t horizon, std::size_t first_target)
{
  validate_problem(costs, horizon);
  if (horizon == 0U || horizon > costs.candidate_count() ||
    first_target == 0U || first_target > costs.candidate_count())
  {
    return kInfinity;
  }
  using State = std::pair<std::uint64_t, std::size_t>;
  std::map<State, double> states;
  const std::uint64_t first_mask = std::uint64_t{1} << (first_target - 1U);
  states[{first_mask, first_target}] = costs(0U, first_target);
  for (std::size_t visited = 1U; visited < horizon; ++visited) {
    std::map<State, double> next_states;
    for (const auto & entry : states) {
      const auto mask = entry.first.first;
      const auto current = entry.first.second;
      for (std::size_t next = 1U; next <= costs.candidate_count(); ++next) {
        const std::uint64_t bit = std::uint64_t{1} << (next - 1U);
        if ((mask & bit) != 0U) {
          continue;
        }
        const double candidate = safe_add(entry.second, costs(current, next));
        const State state{mask | bit, next};
        auto found = next_states.find(state);
        if (found == next_states.end() || candidate < found->second) {
          next_states[state] = candidate;
        }
      }
    }
    states.swap(next_states);
  }
  double best = kInfinity;
  for (const auto & entry : states) {
    best = std::min(best, entry.second);
  }
  return best;
}

std::vector<EdgeCostEnvelope> compute_edge_envelopes(
  const CostMatrix & costs, std::size_t horizon, const Edge & perturbed_edge)
{
  validate_problem(costs, horizon);
  std::vector<EdgeCostEnvelope> result(costs.candidate_count() + 1U);
  if (horizon == 0U || horizon > costs.candidate_count() ||
    perturbed_edge.source > costs.candidate_count() ||
    perturbed_edge.target == 0U || perturbed_edge.target > costs.candidate_count())
  {
    return result;
  }
  EnvelopeSolver solver(costs, perturbed_edge);
  for (std::size_t first = 1U; first <= costs.candidate_count(); ++first) {
    const std::uint64_t mask = std::uint64_t{1} << (first - 1U);
    const EnvelopePair suffix = solver.value(mask, first, horizon - 1U);
    if (perturbed_edge.source == 0U && perturbed_edge.target == first) {
      result[first].using_edge_at_zero = safe_add(
        costs(0U, first), std::min(suffix.avoid, suffix.use));
    } else {
      result[first].avoiding_edge = safe_add(costs(0U, first), suffix.avoid);
      result[first].using_edge_at_zero = safe_add(costs(0U, first), suffix.use);
    }
  }
  return result;
}

FirstTargetCompetition evaluate_envelopes(
  const std::vector<EdgeCostEnvelope> & envelopes,
  double nonnegative_delta,
  double epsilon)
{
  FirstTargetCompetition result;
  result.costs.assign(envelopes.size(), kInfinity);
  double best = kInfinity;
  for (std::size_t first = 1U; first < envelopes.size(); ++first) {
    result.costs[first] = envelopes[first].value(nonnegative_delta);
    best = std::min(best, result.costs[first]);
  }
  if (!std::isfinite(best)) {
    return result;
  }
  result.has_exact_k_sequence = true;
  for (std::size_t first = 1U; first < envelopes.size(); ++first) {
    if (approximately_equal(result.costs[first], best, epsilon)) {
      result.tied_first_targets.push_back(first);
    }
  }
  result.selected_first = result.tied_first_targets.front();
  return result;
}

EdgeSensitivity compute_edge_sensitivity(
  const CostMatrix & costs,
  std::size_t horizon,
  const Edge & perturbed_edge,
  double epsilon)
{
  EdgeSensitivity result;
  result.edge = perturbed_edge;
  result.first_target_envelopes = compute_edge_envelopes(costs, horizon, perturbed_edge);
  const FirstTargetCompetition baseline = evaluate_envelopes(
    result.first_target_envelopes, 0.0, epsilon);
  if (!baseline.has_exact_k_sequence) {
    result.state = SensitivityState::NO_COMPETITOR;
    return result;
  }
  result.incumbent_first = baseline.selected_first;
  if (baseline.tied_first_targets.size() > 1U) {
    result.state = SensitivityState::TIED;
    result.critical_delta = 0.0;
    return result;
  }

  bool has_competitor = false;
  bool has_tie_only = false;
  double best_critical = kInfinity;
  std::size_t best_competitor = 0U;
  for (std::size_t competitor = 1U; competitor < result.first_target_envelopes.size(); ++competitor) {
    if (competitor == result.incumbent_first) {
      continue;
    }
    const EdgeCostEnvelope & competitor_envelope = result.first_target_envelopes[competitor];
    if (!std::isfinite(competitor_envelope.value(0.0))) {
      continue;
    }
    has_competitor = true;
    const Crossing crossing = analyze_crossing(
      result.first_target_envelopes[result.incumbent_first], competitor_envelope, epsilon);
    has_tie_only = has_tie_only || crossing.ever_tied;
    if (crossing.strict_after && crossing.critical < best_critical) {
      best_critical = crossing.critical;
      best_competitor = competitor;
    }
  }

  if (!has_competitor) {
    result.state = SensitivityState::NO_COMPETITOR;
  } else if (std::isfinite(best_critical)) {
    result.state = SensitivityState::STRICT_FLIP;
    result.critical_delta = best_critical;
    result.competing_first = best_competitor;
    result.score = 1.0 / std::max(best_critical, epsilon);
  } else if (has_tie_only) {
    result.state = SensitivityState::TIE_ONLY;
  } else {
    result.state = SensitivityState::NO_FINITE_CRITICAL;
  }
  return result;
}

const char * to_string(SensitivityState state)
{
  switch (state) {
    case SensitivityState::STRICT_FLIP: return "STRICT_FLIP";
    case SensitivityState::TIED: return "TIED";
    case SensitivityState::TIE_ONLY: return "TIE_ONLY";
    case SensitivityState::NO_COMPETITOR: return "NO_COMPETITOR";
    case SensitivityState::NO_FINITE_CRITICAL: return "NO_FINITE_CRITICAL";
  }
  return "UNKNOWN";
}

}  // namespace tag_ch2
