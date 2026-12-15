#include "tag_ch2_path_refinement/tag_ch2_offline_evaluator.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>

using namespace tag_ch2;

namespace
{
struct Input
{
  std::string problem_id;
  std::size_t candidate_count{};
  std::size_t horizon{};
  UnifiedCostConfig cost;
  struct Node {std::size_t id{}; double x{}; double y{}; std::int64_t gain{};};
  std::vector<Node> nodes;
  std::map<Edge, double> heuristic;
  std::map<Edge, double> reference;
  std::map<Edge, double> risks;
  bool allow_unreachable_reference{false};
};

std::vector<std::string> split(const std::string & line)
{
  std::vector<std::string> result;
  std::istringstream stream(line);
  std::string field;
  while (std::getline(stream, field, '\t')) {result.push_back(field);}
  return result;
}

Input load(const std::string & path)
{
  std::ifstream input(path);
  if (!input) {throw std::runtime_error("cannot open evaluator input");}
  Input result;
  std::string line;
  while (std::getline(input, line)) {
    if (line.rfind("# tag_ch2_experiment1_2_real_input_v1", 0) == 0) {
      result.allow_unreachable_reference = true;
      continue;
    }
    if (line.empty() || line.front() == '#') {continue;}
    const auto f = split(line);
    if (f.empty()) {continue;}
    if (f[0] == "problem_id" && f.size() == 2U) {result.problem_id = f[1];}
    else if (f[0] == "candidate_count" && f.size() == 2U) {result.candidate_count = std::stoull(f[1]);}
    else if (f[0] == "horizon" && f.size() == 2U) {result.horizon = std::stoull(f[1]);}
    else if (f[0] == "cost" && f.size() == 7U) {
      result.cost = {std::stod(f[1]), std::stod(f[2]), std::stod(f[3]),
        EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED, std::stod(f[4]), std::stod(f[5]),
        std::stod(f[6])};
    } else if (f[0] == "node" && f.size() == 5U) {
      result.nodes.push_back({std::stoull(f[1]), std::stod(f[2]), std::stod(f[3]),
        static_cast<std::int64_t>(std::stoll(f[4]))});
    } else if ((f[0] == "heuristic" || f[0] == "reference" || f[0] == "risk") && f.size() == 4U) {
      auto & target = f[0] == "heuristic" ? result.heuristic :
        (f[0] == "reference" ? result.reference : result.risks);
      const Edge edge{std::stoull(f[1]), std::stoull(f[2])};
      target[edge] = f[3] == "NO_VALID_PATH" ? kInfinity : std::stod(f[3]);
    } else {throw std::runtime_error("invalid evaluator input line: " + line);}
  }
  if (!result.allow_unreachable_reference) {
    for (std::size_t target = 1U; target <= result.candidate_count; ++target) {
      const auto found = result.reference.find({0U, target});
      if (found == result.reference.end() || !std::isfinite(found->second)) {
        throw std::runtime_error("legacy D0 input requires finite reference relations");
      }
    }
    for (std::size_t source = 1U; source <= result.candidate_count; ++source) {
      for (std::size_t target = 1U; target <= result.candidate_count; ++target) {
        const auto found = result.reference.find({source, target});
        if (source != target && (found == result.reference.end() || !std::isfinite(found->second))) {
          throw std::runtime_error("legacy D0 input requires finite reference relations");
        }
      }
    }
  }
  return result;
}

CandidatePoolSnapshot make_pool(const Input & input)
{
  CandidatePoolBuildRequest request;
  request.candidate_pool_snapshot_id = 1U;
  request.map_geometry = {1000U, 1000U, 1.0, {-500.0, -500.0}, 0.0};
  request.map_frame_id = "map";
  const auto robot = std::find_if(input.nodes.begin(), input.nodes.end(),
    [](const Input::Node & node) {return node.id == 0U;});
  if (robot == input.nodes.end()) {throw std::runtime_error("input has no robot node 0");}
  request.robot_pose.position = {robot->x, robot->y};
  request.robot_pose.yaw = 0.0;
  request.robot_pose.frame_id = "map";
  request.robot_pose.timestamp_ns = 1;
  request.robot_pose.pose_source = "offline";
  request.robot_pose.pose_version = 1U;
  request.batch_metadata.source_kind = CandidateSourceKind::SYNTHETIC;
  request.batch_metadata.source_label = "OFFLINE_REFERENCE_REPLAY";
  request.batch_metadata.schema_version = 1U;
  request.batch_metadata.source_revision = "offline-evaluator";
  request.batch_metadata.session_id = "offline-fixed-problem";
  request.batch_metadata.batch_id = 1U;
  request.batch_metadata.parameter_fingerprint = 1U;
  request.batch_metadata.processing_mode = CandidateProcessingMode::NORMAL;
  request.batch_metadata.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
  request.max_candidates = input.candidate_count;
  request.unified_cost = input.cost;
  request.parameter_version = 1U;
  request.map_association.status = SourceAssociationStatus::NOT_VERIFIED;
  for (const auto & node : input.nodes) {
    if (node.id == 0U) {continue;}
    CandidateInput candidate;
    candidate.source_index = node.id - 1U;
    candidate.centroid = {node.x, node.y};
    candidate.center_point = candidate.centroid;
    candidate.goal_point = candidate.centroid;
    candidate.frontier_size = node.gain;
    candidate.source_frame_id = "map";
    candidate.source_kind = CandidateSourceKind::SYNTHETIC;
    candidate.processing_mode = CandidateProcessingMode::NORMAL;
    candidate.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
    request.candidates.push_back(candidate);
  }
  const auto built = build_candidate_pool_snapshot(request);
  if (built.status != CandidatePoolBuildStatus::VALID || !built.snapshot) {
    throw std::runtime_error("failed to build evaluator candidate pool: " + built.reason);
  }
  return *built.snapshot;
}

FrozenSourceIdentity identity()
{
  FrozenSourceIdentity value;
  value.run_id = 9001U; value.decision_id = 1U; value.freeze_id = 1U;
  value.joint_snapshot_id = 1U; value.candidate_pool_snapshot_id = 1U;
  value.map_snapshot_id = 1U; value.occupancy_content_version = 1U;
  value.cost_content_version = 1U; value.candidate_session_id = "offline-fixed-problem";
  value.candidate_batch_id = 1U; value.source_revision = "offline-evaluator";
  value.explorer_parameter_fingerprint = 1U; value.local_parameter_version = 1U;
  value.planner = {"OFFLINE_REFERENCE_REPLAY", "NONE", true,
    "offline-fixed-context", "offline-evaluator", 1U};
  return value;
}

CostMatrix matrix(std::size_t m, const std::map<Edge, double> & values)
{
  CostMatrix result(m);
  for (const auto & item : values) {result(item.first.source, item.first.target) = item.second;}
  return result;
}

OfflineStrategy strategy(const std::string & value)
{
  const std::map<std::string, OfflineStrategy> values{
    {"HEURISTIC_DP", OfflineStrategy::HEURISTIC_DP}, {"RANDOM", OfflineStrategy::RANDOM},
    {"RISK_ONLY", OfflineStrategy::RISK_ONLY}, {"SENSITIVITY_ONLY", OfflineStrategy::SENSITIVITY_ONLY},
    {"ONE_STAGE_ADAPTIVE", OfflineStrategy::ONE_STAGE_ADAPTIVE},
    {"TWO_STAGE_OURS", OfflineStrategy::TWO_STAGE_OURS},
    {"PAPER_LAYERED_OURS_V2", OfflineStrategy::PAPER_LAYERED_OURS_V2},
    {"FULL_MATRIX_QUERY_V1", OfflineStrategy::FULL_MATRIX_QUERY_V1},
    {"FULL_MATRIX_DA_V1", OfflineStrategy::FULL_MATRIX_DA_V1},
    {"FULL_MATRIX_DIRECTION_V1", OfflineStrategy::FULL_MATRIX_DIRECTION_V1},
    {"FULL_MATRIX_DA_DIRECTION_V1", OfflineStrategy::FULL_MATRIX_DA_DIRECTION_V1},
    {"FULL_QUERY_REFERENCE", OfflineStrategy::FULL_QUERY_REFERENCE}};
  const auto found = values.find(value);
  if (found == values.end()) {throw std::invalid_argument("unknown strategy");}
  return found->second;
}

void json_string(std::ostream & out, const std::string & value)
{
  out << '"';
  for (const char c : value) {
    if (c == '"' || c == '\\') {out << '\\' << c;}
    else if (c == '\n') {out << "\\n";}
    else {out << c;}
  }
  out << '"';
}

void optional_number(std::ostream & out, const std::optional<double> & value)
{
  if (value && std::isfinite(*value)) {out << std::setprecision(17) << *value;} else {out << "null";}
}

void emit(const OfflineProblem & problem, const OfflineRunConfig & config,
  const OfflineRunResult & result)
{
  std::cout << '{';
  std::cout << "\"schema\":\"tag_ch2_d0_eval_run_v1\",\"query_source\":\"OFFLINE_REFERENCE_REPLAY\",";
  std::cout << "\"problem_id\":"; json_string(std::cout, problem.problem_id);
  std::cout << ",\"strategy_id\":"; json_string(std::cout, to_string(config.strategy));
  std::cout << ",\"query_budget\":" << config.query_budget << ",\"dp_budget\":" << config.dp_budget;
  std::cout << ",\"phase1_alpha\":" << config.phase1_alpha << ",\"random_seed\":" << config.random_seed;
  std::cout << ",\"selected_first_target\":";
  if (result.selected_first) {std::cout << *result.selected_first;} else {std::cout << "null";}
  std::cout << ",\"selected_sequence\":[";
  for (std::size_t i = 0; i < result.selected_sequence.size(); ++i) {
    if (i) {std::cout << ',';} std::cout << result.selected_sequence[i];
  }
  std::cout << "],\"reference_optimal_first_targets\":[";
  for (std::size_t i = 0; i < result.reference_optimal_first_targets.size(); ++i) {
    if (i) {std::cout << ',';} std::cout << result.reference_optimal_first_targets[i];
  }
  std::cout << "],\"reference_fixed_first_costs\":[";
  for (std::size_t i = 1; i < result.reference_fixed_first_costs.size(); ++i) {
    if (i > 1) {std::cout << ',';}
    if (std::isfinite(result.reference_fixed_first_costs[i])) {
      std::cout << std::setprecision(17) << result.reference_fixed_first_costs[i];
    } else {std::cout << "null";}
  }
  std::cout << "],\"reference_optimal_cost\":";
  if (std::isfinite(result.reference_optimal_cost)) {
    std::cout << std::setprecision(17) << result.reference_optimal_cost;
  } else {std::cout << "null";}
  std::cout << ",\"reference_relation_count\":" <<
    problem.reference_costs.candidate_count() * problem.reference_costs.candidate_count();
  std::cout << ",\"first_target_consistent\":" << (result.first_target_consistent ? "true" : "false");
  std::cout << ",\"selected_first_reference_cost\":"; optional_number(std::cout, result.selected_first_reference_cost);
  std::cout << ",\"decision_loss\":"; optional_number(std::cout, result.decision_loss);
  std::cout << ",\"relative_decision_loss\":"; optional_number(std::cout, result.relative_decision_loss);
  std::cout << ",\"sequence_reference_cost\":"; optional_number(std::cout, result.sequence_reference_cost);
  std::cout << ",\"queries_used\":" << result.queries_used;
  std::cout << ",\"unique_queried_relations\":" << result.unique_queried_relations;
  std::cout << ",\"successful_admissions\":" << result.successful_admissions;
  std::cout << ",\"rejected_admissions\":" << result.rejected_admissions;
  std::cout << ",\"no_valid_path_queries\":" << result.no_valid_path_queries;
  std::cout << ",\"phase1_queries\":" << result.phase1_queries << ",\"phase2_queries\":" << result.phase2_queries;
  std::cout << ",\"baseline_dp_count\":" << result.baseline_dp_count;
  std::cout << ",\"additional_dp_budget_units\":" << result.additional_dp_budget_units;
  std::cout << ",\"sensitivity_evaluation_count\":" << result.sensitivity_evaluation_count;
  std::cout << ",\"sensitivity_compute_count\":" << result.sensitivity_compute_count;
  std::cout << ",\"dp_cache_hit_count\":" << result.dp_cache_hit_count;
  std::cout << ",\"baseline_dp_compute_count\":" << result.baseline_dp_compute_count;
  std::cout << ",\"working_dp_compute_count\":" << result.working_dp_compute_count;
  std::cout << ",\"sensitivity_cache_hit_count\":" << result.sensitivity_cache_hit_count;
  std::cout << ",\"first_target_cache_hit_count\":" << result.first_target_cache_hit_count;
  std::cout << ",\"strategy_total_wall_time_ms\":" << result.strategy_total_wall_time_ms;
  std::cout << ",\"dp_compute_time_ms\":" << result.dp_compute_time_ms;
  std::cout << ",\"oracle_replay_time_ms\":" << result.oracle_replay_time_ms;
  std::cout << ",\"strategy_non_dp_non_oracle_time_ms\":" <<
    result.strategy_non_dp_non_oracle_time_ms;
  std::cout << ",\"reference_evaluation_time_ms\":" << result.reference_evaluation_time_ms;
  std::cout << ",\"baseline_dp_compute_time_ms\":" << result.baseline_dp_compute_time_ms;
  std::cout << ",\"working_dp_compute_time_ms\":" << result.working_dp_compute_time_ms;
  std::cout << ",\"sensitivity_compute_time_ms\":" << result.sensitivity_compute_time_ms;
  std::cout << ",\"process_end_to_end_time_ms\":" << result.process_end_to_end_time_ms;
  std::cout << ",\"dp_measurement_call_count\":" << result.dp_measurement_call_count;
  std::cout << ",\"oracle_measurement_call_count\":" << result.oracle_measurement_call_count;
  std::cout << ",\"selection_status\":"; json_string(std::cout, result.selection_status);
  std::cout << ",\"decision_mode\":"; json_string(std::cout, result.decision_mode);
  std::cout << ",\"selection_basis\":"; json_string(std::cout, result.selection_basis);
  std::cout << ",\"risk_valid\":" << (result.risk_valid ? "true" : "false");
  std::cout << ",\"risk_mode_downgraded\":" << (result.risk_mode_downgraded ? "true" : "false");
  std::cout << ",\"sensitivity_partial\":" << (result.sensitivity_partial ? "true" : "false");
  std::cout << ",\"fallback_reason\":"; json_string(std::cout, result.fallback_reason);
  std::cout << ",\"stop_reason\":"; json_string(std::cout, result.stop_reason);
  std::cout << ",\"matrix_query_status\":"; json_string(std::cout, result.matrix_query_status);
  std::cout << ",\"physical_distance_source\":";
  json_string(std::cout, result.physical_distance_source);
  std::cout << ",\"expected_relation_count\":" << result.expected_relation_count;
  std::cout << ",\"resolved_relation_count\":" << result.resolved_relation_count;
  std::cout << ",\"full_matrix_dp_matches_reference\":" <<
    (result.full_matrix_dp_matches_reference ? "true" : "false");
  std::cout << ",\"selected_distance_advantage_m\":";
  optional_number(std::cout, result.selected_distance_advantage_m);
  std::cout << ",\"selected_direction_cos\":";
  optional_number(std::cout, result.selected_direction_cos);
  std::cout << ",\"selected_combined_score\":";
  optional_number(std::cout, result.selected_combined_score);
  std::cout << ",\"first_goal_scores\":[";
  for (std::size_t i = 0; i < result.first_goal_scores.size(); ++i) {
    if (i) {std::cout << ',';}
    const auto & score = result.first_goal_scores[i];
    std::cout << "{\"first\":" << score.first << ",\"fixed_first_cost\":";
    if (std::isfinite(score.fixed_first_cost)) {std::cout << score.fixed_first_cost;} else {std::cout << "null";}
    std::cout << ",\"direct_distance_m\":";
    if (std::isfinite(score.direct_distance_m)) {std::cout << score.direct_distance_m;} else {std::cout << "null";}
    std::cout << ",\"mean_reference_distance_m\":";
    if (std::isfinite(score.mean_reference_distance_m)) {std::cout << score.mean_reference_distance_m;} else {std::cout << "null";}
    std::cout << ",\"distance_advantage_m\":";
    if (std::isfinite(score.distance_advantage_m)) {std::cout << score.distance_advantage_m;} else {std::cout << "null";}
    std::cout << ",\"direction_cos\":" << score.direction_cos;
    std::cout << ",\"combined_score\":";
    if (std::isfinite(score.combined_score)) {std::cout << score.combined_score;} else {std::cout << "null";}
    std::cout << ",\"in_cost_band\":" << (score.in_cost_band ? "true" : "false");
    std::cout << ",\"direction_status\":";
    json_string(std::cout, to_string(score.direction_status));
    std::cout << '}';
  }
  std::cout << ']';
  std::cout << ",\"selection_trace\":[";
  for (std::size_t i = 0; i < result.selection_trace.size(); ++i) {
    if (i) {std::cout << ',';}
    const auto & trace = result.selection_trace[i];
    std::cout << "{\"selection_index\":" << trace.selection_index << ",\"phase\":";
    json_string(std::cout, trace.phase);
    std::cout << ",\"mode\":"; json_string(std::cout, trace.mode);
    std::cout << ",\"candidate_relations\":[";
    for (std::size_t j = 0; j < trace.candidate_relations.size(); ++j) {
      if (j) {std::cout << ',';}
      std::cout << "[" << trace.candidate_relations[j].source << ',' << trace.candidate_relations[j].target << "]";
    }
    std::cout << "],\"candidate_risk_validity\":[";
    for (std::size_t j = 0; j < trace.candidate_relations.size(); ++j) {
      if (j) {std::cout << ',';}
      const auto missing = std::find(trace.missing_or_invalid_risk_relations.begin(),
        trace.missing_or_invalid_risk_relations.end(), trace.candidate_relations[j]);
      std::cout << (missing == trace.missing_or_invalid_risk_relations.end() ? "true" : "false");
    }
    std::cout << "],\"missing_or_invalid_risk_relations\":[";
    for (std::size_t j = 0; j < trace.missing_or_invalid_risk_relations.size(); ++j) {
      if (j) {std::cout << ',';}
      std::cout << "[" << trace.missing_or_invalid_risk_relations[j].source << ',' <<
        trace.missing_or_invalid_risk_relations[j].target << "]";
    }
    std::cout << "],\"selected_edge\":";
    if (trace.selected_edge) {
      std::cout << "[" << trace.selected_edge->source << ',' << trace.selected_edge->target << "]";
    } else {std::cout << "null";}
    std::cout << ",\"selection_basis\":"; json_string(std::cout, trace.selection_basis);
    std::cout << ",\"sensitivity_state\":"; json_string(std::cout, trace.sensitivity_state);
    std::cout << ",\"sensitivity_score\":"; optional_number(std::cout, trace.sensitivity_score);
    std::cout << ",\"critical_delta\":"; optional_number(std::cout, trace.critical_delta);
    std::cout << ",\"sensitivity_partial\":" << (trace.sensitivity_partial ? "true" : "false");
    std::cout << ",\"matrix_revision\":" << trace.matrix_revision << '}';
  }
  std::cout << "]";
  std::cout << ",\"query_trace\":[";
  for (std::size_t i = 0; i < result.query_trace.size(); ++i) {
    if (i) {std::cout << ',';}
    const auto & q = result.query_trace[i];
    std::cout << "{\"query_index\":" << q.query_index << ",\"source_node_id\":" << q.edge.source
              << ",\"target_node_id\":" << q.edge.target << ",\"phase\":\""
              << to_string(q.phase) << "\",\"cost_before\":" << std::setprecision(17) << q.cost_before
              << ",\"returned_reference_cost\":";
    if (std::isfinite(q.returned_reference_cost)) {std::cout << std::setprecision(17) << q.returned_reference_cost;}
    else {std::cout << "null";}
    std::cout << ",\"cost_after\":";
    if (std::isfinite(q.cost_after)) {std::cout << std::setprecision(17) << q.cost_after;}
    else {std::cout << "null";}
    std::cout << ",\"reference_status\":\"" << q.reference_status << "\""
              << ",\"admission_status\":\"" << to_string(q.admission_status) << "\""
              << ",\"matrix_revision\":" << q.matrix_revision
              << ",\"query_budget_used\":" << q.query_budget_used << '}';
  }
  std::cout << "]}\n";
}
}  // namespace

int main(int argc, char ** argv)
{
  try {
    std::map<std::string, std::string> args;
    for (int i = 1; i + 1 < argc; i += 2) {args[argv[i]] = argv[i + 1];}
    for (const auto & required : {"--input", "--strategy", "--query-budget", "--dp-budget"}) {
      if (args.count(required) == 0U) {throw std::invalid_argument(std::string("missing ") + required);}
    }
    const auto parsed = load(args.at("--input"));
    const auto pool = make_pool(parsed);
    const double tie_epsilon = args.count("--tie-epsilon") ?
      std::stod(args.at("--tie-epsilon")) : kDefaultEpsilon;
    if (!std::isfinite(tie_epsilon) || tie_epsilon < 0.0) {
      throw std::invalid_argument("invalid tie epsilon");
    }
    OfflineProblem problem{parsed.problem_id, pool, identity(),
      matrix(parsed.candidate_count, parsed.heuristic),
      matrix(parsed.candidate_count, parsed.reference), parsed.risks,
      parsed.horizon, tie_epsilon};
    problem.points.resize(parsed.candidate_count + 1U);
    for (const auto & node : parsed.nodes) {
      if (node.id <= parsed.candidate_count) {
        problem.points[node.id] = {node.x, node.y};
      }
    }
    // The frozen 26-Problem inputs carry the existing C3 reference path
    // matrix in the `reference` records.  Reuse it as the physical path
    // length provenance for this offline replay; do not synthesize an online
    // Planner result or fall back to Euclidean proxy distances.
    problem.physical_path_lengths_m = problem.reference_costs;
    problem.physical_distance_source =
      "OFFLINE_C3_REFERENCE_PLANNER_PATH_LENGTH_METRES";
    OfflineRunConfig config;
    config.strategy = strategy(args.at("--strategy"));
    config.query_budget = std::stoull(args.at("--query-budget"));
    config.dp_budget = std::stoull(args.at("--dp-budget"));
    config.phase1_alpha = args.count("--phase1-alpha") ? std::stod(args.at("--phase1-alpha")) : 0.4;
    config.random_seed = args.count("--seed") ? std::stoull(args.at("--seed")) : 0U;
    emit(problem, config, run_offline_strategy(problem, config));
    return 0;
  } catch (const std::exception & error) {
    std::cerr << "offline evaluator failed: " << error.what() << '\n';
    return 2;
  }
}
