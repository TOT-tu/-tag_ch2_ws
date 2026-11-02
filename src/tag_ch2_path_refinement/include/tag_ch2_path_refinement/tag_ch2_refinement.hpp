#pragma once

#include "tag_ch2_path_refinement/tag_ch2_competition.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace tag_ch2
{

enum class QueryOutcome
{
  VALID_PATH,
  EXPLICIT_UNREACHABLE,
  TIMEOUT,
  SERVICE_ERROR,
  STALE_RESULT
};

struct PlannerQueryResult
{
  QueryOutcome outcome{QueryOutcome::SERVICE_ERROR};
  double refined_cost{kInfinity};
  SnapshotToken snapshot;
  std::string detail;
};

class PlannerCostOracle
{
public:
  virtual ~PlannerCostOracle() = default;
  virtual PlannerQueryResult query(
    const Edge & edge,
    const SnapshotToken & snapshot,
    std::uint64_t remaining_time_ms) = 0;
};

struct RefinementConfig
{
  std::size_t horizon{1U};
  std::size_t max_queries{0U};
  std::uint64_t wall_time_budget_ms{0U};
  bool lower_bound_guaranteed{false};
  double epsilon{kDefaultEpsilon};
};

struct QueryPriority
{
  Edge edge;
  double risk{0.0};
  EdgeSensitivity sensitivity;
  int tier{3};
  double primary_score{0.0};
};

struct QueryRecord
{
  QueryPriority priority;
  QueryOutcome outcome{QueryOutcome::SERVICE_ERROR};
  double returned_cost{kInfinity};
  std::uint64_t elapsed_ms_after_query{0U};
  std::string detail;
};

enum class DecisionStatus
{
  CERTIFIED,
  CERTIFIED_TIE,
  QUERY_BUDGET_EXHAUSTED,
  TIME_BUDGET_EXHAUSTED,
  NO_QUERY_CANDIDATE,
  NO_EXACT_K_SEQUENCE,
  LOWER_BOUND_NOT_GUARANTEED,
  SNAPSHOT_CHANGED
};

struct RefinementResult
{
  DecisionStatus status{DecisionStatus::NO_QUERY_CANDIDATE};
  std::size_t selected_first{0U};
  std::vector<std::size_t> certified_tied_first_targets;
  std::size_t query_count{0U};
  bool lower_bound_still_valid{false};
  CostMatrix mixed_costs;
  CostMatrix verified_costs;
  std::vector<QueryRecord> records;

  explicit RefinementResult(std::size_t candidate_count)
  : mixed_costs(candidate_count), verified_costs(candidate_count) {}
};

using RiskMap = std::map<Edge, double>;
using ClockFunction = std::function<std::uint64_t()>;

std::vector<QueryPriority> rank_query_candidates(
  const CostMatrix & mixed_costs,
  std::size_t horizon,
  const RiskMap & risks,
  const std::set<Edge> & attempted,
  double epsilon = kDefaultEpsilon);

void sort_query_priorities(std::vector<QueryPriority> & priorities, double epsilon = kDefaultEpsilon);

RefinementResult run_path_refinement(
  const CostMatrix & lower_costs,
  const RiskMap & risks,
  const SnapshotToken & snapshot,
  const RefinementConfig & config,
  PlannerCostOracle & planner,
  ClockFunction clock = {});

const char * to_string(QueryOutcome outcome);
const char * to_string(DecisionStatus status);

}  // namespace tag_ch2
