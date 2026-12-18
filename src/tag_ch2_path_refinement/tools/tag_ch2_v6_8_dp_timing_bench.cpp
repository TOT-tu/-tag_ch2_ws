#include "tag_ch2_path_refinement/tag_ch2_competition.hpp"
#include "tag_ch2_path_refinement/tag_ch2_full_plancost.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

namespace
{
using namespace tag_ch2;

constexpr std::size_t kSamples = 100U;
constexpr std::size_t kWarmup = 20U;
constexpr std::size_t kRepeats = 100U;
constexpr double kEpsilon = 1.0e-9;

struct TimedResult
{
  double wall_us{};
  double dp_us{};
  bool feasible{};
  std::size_t solved_horizon{};
  std::size_t selected_first{};
  double selected_cost{kInfinity};
};

struct Summary
{
  std::size_t candidate_count{};
  std::size_t horizon{};
  double fixed_median_us{};
  double fixed_p95_us{};
  double adaptive_dp_median_us{};
  double adaptive_dp_p95_us{};
  double adaptive_wall_median_us{};
  double adaptive_wall_p95_us{};
  double checksum{};
};

double percentile(std::vector<double> values, double fraction)
{
  if (values.empty() || fraction <= 0.0 || fraction > 1.0) {
    throw std::invalid_argument("percentile requires non-empty samples and fraction in (0,1]");
  }
  std::sort(values.begin(), values.end());
  const auto index = static_cast<std::size_t>(
    std::ceil(fraction * static_cast<double>(values.size()))) - 1U;
  return values[index];
}

double median(std::vector<double> values)
{
  std::sort(values.begin(), values.end());
  const std::size_t middle = values.size() / 2U;
  if (values.size() % 2U != 0U) {return values[middle];}
  return (values[middle - 1U] + values[middle]) / 2.0;
}

CostMatrix make_matrix(std::size_t sample)
{
  CostMatrix matrix(4U, kInfinity);
  for (std::size_t source = 0U; source <= 4U; ++source) {
    for (std::size_t target = 1U; target <= 4U; ++target) {
      if (source == target) {continue;}
      const bool reachable =
        sample % 3U == 0U ||
        (sample % 3U == 1U && (source == 0U || source == 1U)) ||
        (sample % 3U == 2U && source == 0U);
      if (reachable) {
        matrix(source, target) =
          1.5 + 0.11 * static_cast<double>(
            (sample * 7U + source * 5U + target * 3U) % 41U);
      }
    }
  }
  return matrix;
}

CostMatrix submatrix(const CostMatrix & full, std::size_t count)
{
  CostMatrix matrix(count, kInfinity);
  for (std::size_t source = 0U; source <= count; ++source) {
    for (std::size_t target = 1U; target <= count; ++target) {
      if (source != target) {matrix(source, target) = full(source, target);}
    }
  }
  return matrix;
}

FullPlancostInput make_input(const CostMatrix & matrix, std::size_t sample)
{
  FullPlancostInput input;
  input.session_id = "v68-synthetic-timing-session";
  input.batch_id = sample + 1U;
  input.decision_id = sample + 1U;
  input.snapshot_id = sample + 1U;
  input.source_revision = std::string(40U, 'b');
  input.frame_id = "map";
  input.epoch = 1U;
  input.geometry = {200U, 200U, 0.05, -5.0, -5.0, 0.0, "map"};
  input.robot_position = {0.0, 0.0};
  input.robot_heading_rad = 0.0;
  input.robot_heading_valid = true;
  for (std::size_t i = 1U; i <= matrix.candidate_count(); ++i) {
    input.candidates.push_back({i, {static_cast<double>(i), 0.0}});
  }
  return input;
}

TimedResult time_adaptive_solver(const CostMatrix & matrix, std::size_t horizon, std::size_t sample)
{
  const FullPlancostInput input = make_input(matrix, sample);
  FullPlancostConfig config;
  config.planning_horizon = horizon;
  config.mode = FullPlancostMode::DP;
  config.max_queries = matrix.candidate_count() * matrix.candidate_count();

  const auto start = std::chrono::steady_clock::now();
  const FullPlancostDecisionResult result = run_full_plancost(
    input, config,
    [&matrix](std::size_t source, std::size_t target, const FullPlancostInput & current) {
      FullPlancostRelationResult relation;
      relation.query_id = source * 10U + target;
      relation.source_node = source;
      relation.target_node = target;
      relation.session_id = current.session_id;
      relation.batch_id = current.batch_id;
      relation.frame_id = current.frame_id;
      relation.epoch = current.epoch;
      relation.action_submitted = true;
      relation.action_terminal_confirmed = true;
      relation.cleanup_confirmed = true;
      relation.identity_verified = true;
      relation.verified_start = source == 0U ? current.robot_position :
        current.candidates.at(source - 1U).position;
      relation.verified_goal = current.candidates.at(target - 1U).position;
      const double cost = matrix(source, target);
      if (std::isfinite(cost)) {
        relation.status = FullPlancostRelationStatus::PLANNED;
        relation.path_length_m = cost;
        relation.reason = "SYNTHETIC_PLANNER_RESPONSE";
      } else {
        relation.status = FullPlancostRelationStatus::TRUSTED_UNREACHABLE;
        relation.reason = "SYNTHETIC_TRUSTED_UNREACHABLE";
      }
      return relation;
    });
  const auto end = std::chrono::steady_clock::now();

  TimedResult timed;
  timed.wall_us = std::chrono::duration<double, std::micro>(end - start).count();
  timed.dp_us = result.dp_compute_time_ms * 1000.0;
  timed.feasible = result.status == FullPlancostDecisionStatus::DECISION_SELECTED;
  timed.solved_horizon = result.effective_horizon;
  if (timed.feasible && result.selected_first > 0U &&
    result.selected_first <= matrix.candidate_count())
  {
    timed.selected_first = result.selected_first;
    timed.selected_cost = result.competition ?
      result.competition->costs[result.selected_first] : kInfinity;
  }
  return timed;
}

TimedResult time_fixed_solver(const CostMatrix & matrix, std::size_t horizon)
{
  const auto start = std::chrono::steady_clock::now();
  const FirstTargetCompetition result = compute_first_target_competition(
    matrix, horizon, kEpsilon);
  const auto end = std::chrono::steady_clock::now();

  TimedResult timed;
  timed.wall_us = std::chrono::duration<double, std::micro>(end - start).count();
  timed.dp_us = timed.wall_us;
  timed.feasible = result.has_exact_k_sequence;
  timed.solved_horizon = timed.feasible ? horizon : 0U;
  if (timed.feasible && result.selected_first > 0U &&
    result.selected_first < result.costs.size())
  {
    timed.selected_first = result.selected_first;
    timed.selected_cost = result.costs[result.selected_first];
  }
  return timed;
}

void add_checksum(double & checksum, const TimedResult & result)
{
  checksum += result.feasible ? result.selected_cost : 0.125;
  checksum += static_cast<double>(result.solved_horizon + result.selected_first) * 1.0e-6;
}

struct CapturedMatrix
{
  CapturedMatrix(std::uint64_t run_value, std::uint64_t decision_value,
    std::uint64_t batch_value)
  : run(run_value), decision_id(decision_value), batch_id(batch_value), costs(4U, kInfinity) {}

  std::uint64_t run{};
  std::uint64_t decision_id{};
  std::uint64_t batch_id{};
  CostMatrix costs;
  std::array<bool, 16U> seen{};
  std::array<std::string, 16U> classifications{};
  std::array<std::uint64_t, 16U> query_ids{};
};

struct RealTiming
{
  double fixed_layer_us{};
  double adaptive_attempts_us{};
  double reconstruction_us{};
  double adaptive_dp_total_us{};
  double outer_wall_us{};
  bool fixed_feasible{};
  bool adaptive_feasible{};
  std::size_t solved_horizon{};
  std::size_t fixed_first{};
  std::size_t adaptive_first{};
  std::size_t actual_attempt_count{};
  double fixed_cost{kInfinity};
  double adaptive_cost{kInfinity};
  std::string attempted_layers;
  std::string selected_sequence;
};

std::vector<std::string> split_csv(const std::string & line)
{
  std::vector<std::string> fields;
  std::size_t begin = 0U;
  while (true) {
    const std::size_t separator = line.find(',', begin);
    if (separator == std::string::npos) {
      fields.push_back(line.substr(begin));
      break;
    }
    fields.push_back(line.substr(begin, separator - begin));
    begin = separator + 1U;
  }
  return fields;
}

std::uint64_t parse_u64(const std::string & value, const std::string & field)
{
  std::size_t parsed = 0U;
  const auto result = std::stoull(value, &parsed);
  if (parsed != value.size()) {
    throw std::runtime_error("INVALID_INTEGER_FIELD:" + field);
  }
  return result;
}

double parse_finite_nonnegative(const std::string & value, const std::string & field)
{
  std::size_t parsed = 0U;
  const double result = std::stod(value, &parsed);
  if (parsed != value.size() || !std::isfinite(result) || result < 0.0) {
    throw std::runtime_error("INVALID_FINITE_COST_FIELD:" + field);
  }
  return result;
}

std::size_t edge_index(std::size_t source, std::size_t target)
{
  std::size_t index = 0U;
  for (std::size_t u = 0U; u <= 4U; ++u) {
    for (std::size_t v = 1U; v <= 4U; ++v) {
      if (u == v) {continue;}
      if (u == source && v == target) {return index;}
      ++index;
    }
  }
  throw std::runtime_error("EDGE_OUTSIDE_M4_DOMAIN");
}

std::uint64_t fnv1a64(const std::string & value)
{
  std::uint64_t hash = 14695981039346656037ULL;
  for (const unsigned char byte : value) {
    hash ^= static_cast<std::uint64_t>(byte);
    hash *= 1099511628211ULL;
  }
  return hash;
}

std::string checksum_hex(const std::string & value)
{
  std::ostringstream stream;
  stream << std::hex << std::setfill('0') << std::setw(16) << fnv1a64(value);
  return stream.str();
}

std::string matrix_canonical(const CostMatrix & matrix, std::size_t count)
{
  std::ostringstream stream;
  stream << count << ';' << std::setprecision(17);
  for (std::size_t source = 0U; source <= count; ++source) {
    for (std::size_t target = 1U; target <= count; ++target) {
      if (source == target) {continue;}
      stream << source << ':' << target << '=';
      const double cost = matrix(source, target);
      if (std::isfinite(cost)) {
        stream << cost;
      } else {
        stream << "TRUSTED_UNREACHABLE";
      }
      stream << ';';
    }
  }
  return stream.str();
}

std::vector<CapturedMatrix> read_captured_matrices(const std::string & path)
{
  std::ifstream input(path);
  if (!input) {throw std::runtime_error("B5_MATRIX_INPUT_OPEN_FAILED:" + path);}
  std::string line;
  if (!std::getline(input, line) ||
    line != "run,decision_id,batch_id,candidate_count,source,target,classification,cost,physical_path_length_m,query_id_by_order")
  {
    throw std::runtime_error("B5_MATRIX_INPUT_HEADER_MISMATCH");
  }

  std::map<std::tuple<std::uint64_t, std::uint64_t, std::uint64_t>, CapturedMatrix> matrices;
  std::size_t row_count = 0U;
  while (std::getline(input, line)) {
    if (line.empty()) {continue;}
    const auto fields = split_csv(line);
    if (fields.size() != 10U) {throw std::runtime_error("B5_MATRIX_INPUT_COLUMN_COUNT");}
    const auto run = parse_u64(fields[0], "run");
    const auto decision = parse_u64(fields[1], "decision_id");
    const auto batch = parse_u64(fields[2], "batch_id");
    const auto count = parse_u64(fields[3], "candidate_count");
    const auto source = parse_u64(fields[4], "source");
    const auto target = parse_u64(fields[5], "target");
    const auto key = std::make_tuple(run, decision, batch);
    auto found = matrices.find(key);
    if (found == matrices.end()) {
      found = matrices.emplace(key, CapturedMatrix(run, decision, batch)).first;
    }
    CapturedMatrix & matrix = found->second;
    if (count != 4U || source > 4U || target == 0U || target > 4U ||
      source == target)
    {
      throw std::runtime_error("B5_MATRIX_INPUT_EDGE_BOUNDS");
    }
    const std::size_t index = edge_index(
      static_cast<std::size_t>(source), static_cast<std::size_t>(target));
    if (matrix.seen[index]) {throw std::runtime_error("B5_MATRIX_INPUT_DUPLICATE_EDGE");}
    matrix.seen[index] = true;
    matrix.classifications[index] = fields[6];
    matrix.query_ids[index] = parse_u64(fields[9], "query_id_by_order");
    if (fields[6] == "FINITE") {
      if (fields[7].empty() || fields[8].empty()) {
        throw std::runtime_error("B5_FINITE_EDGE_MISSING_COST");
      }
      const double cost = parse_finite_nonnegative(fields[7], "cost");
      const double physical = parse_finite_nonnegative(fields[8], "physical_path_length_m");
      if (std::abs(cost - physical) > 1.0e-10 * std::max(1.0, cost)) {
        throw std::runtime_error("B5_COST_AND_PHYSICAL_LENGTH_MISMATCH");
      }
      matrix.costs(static_cast<std::size_t>(source), static_cast<std::size_t>(target)) = cost;
    } else if (fields[6] == "TRUSTED_UNREACHABLE") {
      if (!fields[7].empty() || !fields[8].empty()) {
        throw std::runtime_error("B5_UNREACHABLE_EDGE_HAS_COST");
      }
      matrix.costs(static_cast<std::size_t>(source), static_cast<std::size_t>(target)) = kInfinity;
    } else {
      throw std::runtime_error("B5_MATRIX_INPUT_UNQUALIFIED_EDGE:" + fields[6]);
    }
    ++row_count;
  }
  if (matrices.size() != 48U || row_count != 48U * 16U) {
    throw std::runtime_error("B5_MATRIX_INPUT_EXPECTED_48_BY_16");
  }

  std::vector<CapturedMatrix> result;
  result.reserve(matrices.size());
  for (auto & entry : matrices) {
    CapturedMatrix & matrix = entry.second;
    std::set<std::uint64_t> query_ids;
    for (std::size_t index = 0U; index < matrix.seen.size(); ++index) {
      if (!matrix.seen[index] || !query_ids.insert(matrix.query_ids[index]).second) {
        throw std::runtime_error("B5_MATRIX_INPUT_INCOMPLETE_OR_DUPLICATE_QUERY_ID");
      }
    }
    if (query_ids.size() != 16U) {
      throw std::runtime_error("B5_MATRIX_INPUT_QUERY_ID_COUNT");
    }
    result.push_back(std::move(matrix));
  }
  return result;
}

FullPlancostInput make_real_input(const CostMatrix & matrix, const CapturedMatrix & source)
{
  FullPlancostInput input;
  input.session_id = "B4-" + std::to_string(source.run) + "-" +
    std::to_string(source.decision_id) + "-" + std::to_string(source.batch_id);
  input.batch_id = source.batch_id;
  input.decision_id = source.decision_id;
  input.snapshot_id = source.batch_id;
  input.source_revision = std::string(40U, 'b');
  input.frame_id = "map";
  input.epoch = 1U;
  input.geometry = {200U, 200U, 0.05, -5.0, -5.0, 0.0, "map"};
  input.robot_position = {0.0, 0.0};
  input.robot_heading_rad = 0.0;
  input.robot_heading_valid = true;
  for (std::size_t index = 1U; index <= matrix.candidate_count(); ++index) {
    input.candidates.push_back({index, {static_cast<double>(index), 0.0}});
  }
  return input;
}

RealTiming time_real_matrix(const CostMatrix & matrix, const CapturedMatrix & source,
  std::size_t horizon)
{
  const auto fixed_start = std::chrono::steady_clock::now();
  const FirstTargetCompetition fixed = compute_first_target_competition(
    matrix, horizon, kEpsilon);
  const auto fixed_end = std::chrono::steady_clock::now();

  const FullPlancostInput input = make_real_input(matrix, source);
  FullPlancostConfig config;
  config.planning_horizon = horizon;
  config.mode = FullPlancostMode::DP;
  config.max_queries = matrix.candidate_count() * matrix.candidate_count();
  const auto adaptive_start = std::chrono::steady_clock::now();
  const FullPlancostDecisionResult adaptive = run_full_plancost(
    input, config,
    [&matrix](std::size_t source_node, std::size_t target_node,
      const FullPlancostInput & current) {
      FullPlancostRelationResult relation;
      relation.query_id = source_node * 10U + target_node;
      relation.source_node = source_node;
      relation.target_node = target_node;
      relation.session_id = current.session_id;
      relation.batch_id = current.batch_id;
      relation.frame_id = current.frame_id;
      relation.epoch = current.epoch;
      relation.action_submitted = true;
      relation.action_terminal_confirmed = true;
      relation.cleanup_confirmed = true;
      relation.identity_verified = true;
      relation.verified_start = source_node == 0U ? current.robot_position :
        current.candidates.at(source_node - 1U).position;
      relation.verified_goal = current.candidates.at(target_node - 1U).position;
      const double cost = matrix(source_node, target_node);
      if (std::isfinite(cost)) {
        relation.status = FullPlancostRelationStatus::PLANNED;
        relation.path_length_m = cost;
        relation.reason = "B4_CAPTURED_MATRIX_REPLAY";
      } else {
        relation.status = FullPlancostRelationStatus::TRUSTED_UNREACHABLE;
        relation.reason = "B4_CAPTURED_TRUSTED_UNREACHABLE";
      }
      return relation;
    });
  const auto adaptive_end = std::chrono::steady_clock::now();

  RealTiming timed;
  timed.fixed_layer_us =
    std::chrono::duration<double, std::micro>(fixed_end - fixed_start).count();
  timed.outer_wall_us =
    std::chrono::duration<double, std::micro>(adaptive_end - adaptive_start).count();
  timed.fixed_feasible = fixed.has_exact_k_sequence;
  if (timed.fixed_feasible && fixed.selected_first > 0U &&
    fixed.selected_first < fixed.costs.size())
  {
    timed.fixed_first = fixed.selected_first;
    timed.fixed_cost = fixed.costs[fixed.selected_first];
  }
  timed.adaptive_feasible = adaptive.status == FullPlancostDecisionStatus::DECISION_SELECTED;
  timed.solved_horizon = adaptive.effective_horizon;
  if (timed.adaptive_feasible && adaptive.selected_first > 0U &&
    adaptive.selected_first <= matrix.candidate_count() && adaptive.competition)
  {
    timed.adaptive_first = adaptive.selected_first;
    timed.adaptive_cost = adaptive.competition->costs[adaptive.selected_first];
    for (const std::size_t node : adaptive.selected_sequence) {
      if (!timed.selected_sequence.empty()) {timed.selected_sequence += ';';}
      timed.selected_sequence += std::to_string(node);
    }
  }
  double attempt_sum_ms = 0.0;
  std::ostringstream attempts;
  for (const auto & attempt : adaptive.horizon_attempts) {
    if (timed.actual_attempt_count != 0U) {attempts << ';';}
    attempts << attempt.horizon;
    ++timed.actual_attempt_count;
    attempt_sum_ms += attempt.dp_duration_ms;
  }
  timed.attempted_layers = attempts.str();
  timed.adaptive_attempts_us = attempt_sum_ms * 1000.0;
  timed.adaptive_dp_total_us = adaptive.dp_compute_time_ms * 1000.0;
  timed.reconstruction_us = timed.adaptive_dp_total_us - timed.adaptive_attempts_us;
  if (timed.reconstruction_us < -1.0e-6) {
    throw std::runtime_error("B5_NEGATIVE_RECONSTRUCTION_COMPONENT");
  }
  timed.reconstruction_us = std::max(0.0, timed.reconstruction_us);
  return timed;
}

struct TimingStatistics
{
  std::vector<double> fixed;
  std::vector<double> attempts;
  std::vector<double> reconstruction;
  std::vector<double> dp_total;
  std::vector<double> outer_wall;
  std::vector<double> actual_attempt_count;
  std::size_t reduced_count{};
  std::size_t no_solution_count{};
};

void add_real_timing(TimingStatistics & stats, const RealTiming & timing,
  std::size_t configured_horizon)
{
  stats.fixed.push_back(timing.fixed_layer_us);
  stats.attempts.push_back(timing.adaptive_attempts_us);
  stats.reconstruction.push_back(timing.reconstruction_us);
  stats.dp_total.push_back(timing.adaptive_dp_total_us);
  stats.outer_wall.push_back(timing.outer_wall_us);
  stats.actual_attempt_count.push_back(static_cast<double>(timing.actual_attempt_count));
  if (timing.adaptive_feasible && timing.solved_horizon < configured_horizon) {
    ++stats.reduced_count;
  } else if (!timing.adaptive_feasible) {
    ++stats.no_solution_count;
  }
}

void write_statistics(std::ostream & output, const TimingStatistics & stats)
{
  output << std::fixed << std::setprecision(9)
         << median(stats.fixed) << ',' << percentile(stats.fixed, 0.95) << ','
         << median(stats.attempts) << ',' << percentile(stats.attempts, 0.95) << ','
         << median(stats.reconstruction) << ',' << percentile(stats.reconstruction, 0.95) << ','
         << median(stats.dp_total) << ',' << percentile(stats.dp_total, 0.95) << ','
         << median(stats.outer_wall) << ',' << percentile(stats.outer_wall, 0.95) << ','
         << median(stats.actual_attempt_count) << ',' << stats.reduced_count << ','
         << stats.no_solution_count;
}

int run_real_benchmark(const std::string & input_csv, const std::string & output_prefix)
{
  const auto matrices = read_captured_matrices(input_csv);
  const std::string summary_path = output_prefix + ".summary.csv";
  const std::string per_matrix_path = output_prefix + ".per_matrix.csv";
  const std::string raw_path = output_prefix + ".raw.csv";
  const std::string metadata_path = output_prefix + ".metadata.txt";
  std::ofstream summary(summary_path);
  std::ofstream per_matrix(per_matrix_path);
  std::ofstream raw(raw_path);
  std::ofstream metadata(metadata_path);
  if (!summary || !per_matrix || !raw || !metadata) {
    std::cerr << "B5_REAL_OUTPUT_OPEN_FAILED\n";
    return 2;
  }

  const std::string stats_header =
    "fixed_layer_median_us,fixed_layer_p95_us,adaptive_attempt_sum_median_us,"
    "adaptive_attempt_sum_p95_us,reconstruction_median_us,reconstruction_p95_us,"
    "adaptive_dp_total_median_us,adaptive_dp_total_p95_us,outer_wall_median_us,"
    "outer_wall_p95_us,median_actual_attempt_layers,samples_reduced_below_K,"
    "samples_without_positive_solution";
  summary << "dataset,M,K,theoretical_relations,matrix_count,repeats_per_matrix,"
          << "warmup_per_configuration,sample_count," << stats_header << '\n';
  per_matrix << "dataset,matrix_id,run,decision_id,batch_id,M,K,matrix_checksum,"
             << "subgraph_checksum,sample_count," << stats_header << '\n';
  raw << "dataset,matrix_id,run,decision_id,batch_id,M,K,repeat,configured_K,"
      << "actual_attempt_count,attempted_layers,fixed_layer_us,adaptive_attempt_sum_us,"
      << "reconstruction_us,adaptive_dp_total_us,outer_wall_us,fixed_feasible,"
      << "adaptive_feasible,adaptive_solved_horizon,fixed_selected_first,"
      << "adaptive_selected_first,selected_sequence,fixed_selected_cost,"
      << "adaptive_selected_cost,matrix_checksum,subgraph_checksum\n";
  metadata << "dataset=B4_HARDENED_CAPTURED_M4_MATRIX_REPLAY_NOT_NEW_NAV2_QUERIES\n"
           << "input_csv=" << input_csv << "\n"
           << "matrix_count=" << matrices.size() << "\n"
           << "directed_edges_per_matrix=16\n"
           << "configurations=M=3/4,K=2/3\n"
           << "repeats_per_matrix=" << kRepeats << "\n"
           << "warmup_per_configuration=" << kWarmup << "\n"
           << "samples_per_configuration=" << matrices.size() * kRepeats << "\n"
           << "p95_definition=nearest_rank_ceil_0.95_times_n\n"
           << "fixed_layer_scope=compute_first_target_competition_only\n"
           << "adaptive_attempt_sum_scope=sum_of_actual_horizon_attempt_dp_duration_ms\n"
           << "reconstruction_scope=dp_compute_time_ms_minus_actual_attempt_sum\n"
           << "adaptive_dp_total_scope=FullPlancostDecisionResult.dp_compute_time_ms\n"
           << "outer_wall_scope=run_full_plancost_with_immediate_captured_matrix_responses\n"
           << "no_external_planner_wait=true\n"
           << "compiler=" << __VERSION__ << "\n"
           << "cplusplus=" << __cplusplus << "\n"
#ifdef NDEBUG
           << "ndebug=defined\n"
#else
           << "ndebug=undefined\n"
#endif
#ifdef __OPTIMIZE__
           << "optimize_macro=defined\n"
#else
           << "optimize_macro=undefined\n"
#endif
           << "hardware_concurrency=" << std::thread::hardware_concurrency() << "\n";

  for (const std::size_t count : {3U, 4U}) {
    for (const std::size_t horizon : {2U, 3U}) {
      TimingStatistics overall;
      for (std::size_t warmup = 0U; warmup < kWarmup; ++warmup) {
        const CapturedMatrix & captured = matrices[warmup % matrices.size()];
        const CostMatrix matrix = submatrix(captured.costs, count);
        static_cast<void>(time_real_matrix(matrix, captured, horizon));
      }
      for (const CapturedMatrix & captured : matrices) {
        const CostMatrix matrix = submatrix(captured.costs, count);
        const std::string matrix_identity = std::to_string(captured.run) + ':' +
          std::to_string(captured.decision_id) + ':' + std::to_string(captured.batch_id) + ':';
        const std::string full_checksum = checksum_hex(
          matrix_identity + matrix_canonical(captured.costs, 4U));
        const std::string subgraph_checksum = checksum_hex(
          matrix_identity + matrix_canonical(matrix, count));
        TimingStatistics per_matrix_stats;
        for (std::size_t repeat = 0U; repeat < kRepeats; ++repeat) {
          const RealTiming timing = time_real_matrix(matrix, captured, horizon);
          add_real_timing(overall, timing, horizon);
          add_real_timing(per_matrix_stats, timing, horizon);
          raw << "B4_CAPTURED," << captured.run << ':' << captured.decision_id << ':'
              << captured.batch_id << ',' << captured.run << ',' << captured.decision_id << ','
              << captured.batch_id << ',' << count << ',' << horizon << ',' << repeat << ','
              << horizon << ',' << timing.actual_attempt_count << ','
              << timing.attempted_layers << ',' << std::fixed << std::setprecision(9)
              << timing.fixed_layer_us << ',' << timing.adaptive_attempts_us << ','
              << timing.reconstruction_us << ',' << timing.adaptive_dp_total_us << ','
              << timing.outer_wall_us << ',' << (timing.fixed_feasible ? "true" : "false") << ','
              << (timing.adaptive_feasible ? "true" : "false") << ','
              << timing.solved_horizon << ',' << timing.fixed_first << ','
              << timing.adaptive_first << ',' << timing.selected_sequence << ','
              << std::setprecision(17) << timing.fixed_cost << ',' << timing.adaptive_cost << ','
              << full_checksum << ',' << subgraph_checksum << '\n';
        }
        per_matrix << "B4_CAPTURED," << captured.run << ':' << captured.decision_id << ':'
                   << captured.batch_id << ',' << captured.run << ',' << captured.decision_id
                   << ',' << captured.batch_id << ',' << count << ',' << horizon << ','
                   << full_checksum << ',' << subgraph_checksum << ','
                   << per_matrix_stats.fixed.size() << ',';
        write_statistics(per_matrix, per_matrix_stats);
        per_matrix << '\n';
      }
      summary << "B4_CAPTURED," << count << ',' << horizon << ',' << count * count << ','
              << matrices.size() << ',' << kRepeats << ',' << kWarmup << ','
              << overall.fixed.size() << ',';
      write_statistics(summary, overall);
      summary << '\n';
      std::cout << "B5_REAL M=" << count << " K=" << horizon
                << " relations=" << count * count
                << " matrices=" << matrices.size()
                << " samples=" << overall.fixed.size()
                << " reduced_samples=" << overall.reduced_count
                << " no_solution_samples=" << overall.no_solution_count
                << " fixed_median_us=" << median(overall.fixed)
                << " adaptive_attempt_sum_median_us=" << median(overall.attempts)
                << " reconstruction_median_us=" << median(overall.reconstruction)
                << " adaptive_dp_total_median_us=" << median(overall.dp_total)
                << " outer_wall_median_us=" << median(overall.outer_wall) << '\n';
    }
  }
  return 0;
}
}  // namespace

int main(int argc, char ** argv)
{
  if (argc == 4 && std::string(argv[1]) == "--real") {
    try {
      return run_real_benchmark(argv[2], argv[3]);
    } catch (const std::exception & error) {
      std::cerr << "B5_REAL_BENCHMARK_FAILED:" << error.what() << '\n';
      return 2;
    }
  }
  if (argc > 2) {
    std::cerr << "USAGE: tag_ch2_v6_8_dp_timing_bench [summary.csv] | "
              << "tag_ch2_v6_8_dp_timing_bench --real <matrix-input.csv> <output-prefix>\n";
    return 2;
  }
  const std::string summary_path =
    argc > 1 ? argv[1] : "/tmp/v6_8_dp_timing_summary.csv";
  const std::string raw_path = summary_path + ".raw.csv";
  const std::string metadata_path = summary_path + ".metadata.txt";

  std::vector<CostMatrix> matrices;
  matrices.reserve(kSamples);
  for (std::size_t sample = 0U; sample < kSamples; ++sample) {
    matrices.push_back(make_matrix(sample));
  }

  std::ofstream summary(summary_path);
  std::ofstream raw(raw_path);
  std::ofstream metadata(metadata_path);
  if (!summary || !raw || !metadata) {
    std::cerr << "TIMING_OUTPUT_OPEN_FAILED\n";
    return 2;
  }
  summary << "dataset,solver,M,K,theoretical_relations,matrix_count,repeats_per_matrix,"
          << "warmup_per_configuration,fixed_median_us,fixed_p95_us,"
          << "adaptive_dp_median_us,adaptive_dp_p95_us,"
          << "adaptive_wall_median_us,adaptive_wall_p95_us,checksum\n";
  raw << "dataset,solver,matrix_id,M,K,epsilon,repeat,wall_us,dp_us,feasible,"
      << "solved_horizon,selected_first,selected_cost\n";
  metadata << "dataset=SYNTHETIC_DETERMINISTIC_NOT_REAL_CAPTURED_MATRIX\n"
           << "sample_count=" << kSamples << "\n"
           << "repeats_per_matrix=" << kRepeats << "\n"
           << "warmup_per_configuration=" << kWarmup << "\n"
           << "epsilon=" << std::setprecision(17) << kEpsilon << "\n"
           << "edge_weight_formula=1.5 + 0.11*((sample*7 + source*5 + target*3) % 41)\n"
           << "topology_schedule=sample_mod_3_0_all_edges;1_start_and_node1_outgoing;2_start_edges_only\n"
           << "compiler=" << __VERSION__ << "\n"
           << "cplusplus=" << __cplusplus << "\n"
#ifdef NDEBUG
           << "ndebug=defined\n"
#else
           << "ndebug=undefined\n"
#endif
           << "hardware_concurrency=" << std::thread::hardware_concurrency() << "\n"
           << "adaptive_wall_scope=run_full_plancost_with_immediate_synthetic_responses\n"
           << "adaptive_dp_scope=FullPlancostDecisionResult.dp_compute_time_ms_excludes_query_wait\n";

  for (const std::size_t count : {3U, 4U}) {
    for (const std::size_t horizon : {2U, 3U}) {
      std::vector<double> fixed_times;
      std::vector<double> adaptive_dp_times;
      std::vector<double> adaptive_wall_times;
      fixed_times.reserve(kSamples * kRepeats);
      adaptive_dp_times.reserve(kSamples * kRepeats);
      adaptive_wall_times.reserve(kSamples * kRepeats);
      double checksum = 0.0;

      for (std::size_t warmup = 0U; warmup < kWarmup; ++warmup) {
        const CostMatrix matrix = submatrix(matrices[warmup % kSamples], count);
        add_checksum(checksum, time_fixed_solver(matrix, horizon));
        add_checksum(checksum, time_adaptive_solver(matrix, horizon, warmup));
      }

      for (std::size_t sample = 0U; sample < kSamples; ++sample) {
        const CostMatrix matrix = submatrix(matrices[sample], count);
        for (std::size_t repeat = 0U; repeat < kRepeats; ++repeat) {
          const TimedResult fixed = time_fixed_solver(matrix, horizon);
          const TimedResult adaptive = time_adaptive_solver(matrix, horizon, sample);
          fixed_times.push_back(fixed.wall_us);
          adaptive_dp_times.push_back(adaptive.dp_us);
          adaptive_wall_times.push_back(adaptive.wall_us);
          add_checksum(checksum, fixed);
          add_checksum(checksum, adaptive);
          raw << "SYNTHETIC,FIXED," << sample << "," << count << "," << horizon << ","
              << std::setprecision(17) << kEpsilon << "," << repeat << ","
              << std::fixed << std::setprecision(9) << fixed.wall_us << ","
              << fixed.dp_us << "," << (fixed.feasible ? "true" : "false") << ","
              << fixed.solved_horizon << "," << fixed.selected_first << ","
              << fixed.selected_cost << "\n";
          raw << "SYNTHETIC,ADAPTIVE," << sample << "," << count << "," << horizon << ","
              << std::setprecision(17) << kEpsilon << "," << repeat << ","
              << std::fixed << std::setprecision(9) << adaptive.wall_us << ","
              << adaptive.dp_us << "," << (adaptive.feasible ? "true" : "false") << ","
              << adaptive.solved_horizon << "," << adaptive.selected_first << ","
              << adaptive.selected_cost << "\n";
        }
      }

      Summary row;
      row.candidate_count = count;
      row.horizon = horizon;
      row.fixed_median_us = median(fixed_times);
      row.fixed_p95_us = percentile(fixed_times, 0.95);
      row.adaptive_dp_median_us = median(adaptive_dp_times);
      row.adaptive_dp_p95_us = percentile(adaptive_dp_times, 0.95);
      row.adaptive_wall_median_us = median(adaptive_wall_times);
      row.adaptive_wall_p95_us = percentile(adaptive_wall_times, 0.95);
      row.checksum = checksum;
      summary << "SYNTHETIC,DP," << count << "," << horizon << "," << count * count << ","
              << kSamples << "," << kRepeats << "," << kWarmup << ","
              << std::fixed << std::setprecision(9) << row.fixed_median_us << ","
              << row.fixed_p95_us << "," << row.adaptive_dp_median_us << ","
              << row.adaptive_dp_p95_us << "," << row.adaptive_wall_median_us << ","
              << row.adaptive_wall_p95_us << "," << row.checksum << "\n";
      std::cout << "SYNTHETIC M=" << count << " K=" << horizon
                << " relations=" << count * count
                << " fixed_median_us=" << row.fixed_median_us
                << " fixed_p95_us=" << row.fixed_p95_us
                << " adaptive_dp_median_us=" << row.adaptive_dp_median_us
                << " adaptive_dp_p95_us=" << row.adaptive_dp_p95_us
                << " adaptive_wall_median_us=" << row.adaptive_wall_median_us
                << " adaptive_wall_p95_us=" << row.adaptive_wall_p95_us
                << " checksum=" << checksum << "\n";
    }
  }
  return 0;
}
