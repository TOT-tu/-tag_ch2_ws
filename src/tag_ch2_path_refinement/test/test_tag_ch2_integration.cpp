#include "tag_ch2_path_refinement/tag_ch2_risk_features.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <future>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
using namespace tag_ch2;
using Clock = std::chrono::steady_clock;
constexpr RiskWeights kWeights{0.4, 0.2, 0.4};
constexpr const char * kLabel = "Synthetic validation snapshot";

void check(bool condition, const std::string & message)
{
  if (!condition) {
    throw std::runtime_error(message);
  }
}

const char * status_name(RiskFeatureStatus status)
{
  switch (status) {
    case RiskFeatureStatus::VALID: return "VALID";
    case RiskFeatureStatus::TRUNCATED: return "TRUNCATED";
    case RiskFeatureStatus::EMPTY_CORRIDOR: return "EMPTY_CORRIDOR";
    case RiskFeatureStatus::NO_VALID_COST: return "NO_VALID_COST";
  }
  throw std::logic_error("unknown risk state");
}

template<typename T>
void optional_csv(std::ostream & out, const std::optional<T> & value)
{
  if (value) {
    out << *value;
  }
}

void equal(const RiskFeatureResult & a, const RiskFeatureResult & b)
{
  check(a.status == b.status && a.corridor.status == b.corridor.status &&
    a.corridor.cell_indices == b.corridor.cell_indices &&
    a.corridor.grid_cell_count == b.corridor.grid_cell_count &&
    grid_geometry_exactly_equal(a.corridor.geometry, b.corridor.geometry) &&
    a.occupied_ratio == b.occupied_ratio && a.unknown_ratio == b.unknown_ratio &&
    a.cost_exposure == b.cost_exposure && a.risk_score == b.risk_score &&
    a.corridor_cell_count == b.corridor_cell_count &&
    a.valid_cost_sample_count == b.valid_cost_sample_count &&
    a.cost_sample_coverage == b.cost_sample_coverage && a.diagnostic == b.diagnostic &&
    a.occupancy_features.status == b.occupancy_features.status &&
    a.occupancy_features.occupied_cell_count == b.occupancy_features.occupied_cell_count &&
    a.occupancy_features.unknown_cell_count == b.occupancy_features.unknown_cell_count &&
    a.cost_features.status == b.cost_features.status &&
    a.cost_features.accumulated_cost == b.cost_features.accumulated_cost &&
    a.cost_features.mapped_cost_indices == b.cost_features.mapped_cost_indices &&
    a.cost_features.unknown_cost_sample_count == b.cost_features.unknown_cost_sample_count &&
    a.cost_features.out_of_bounds_sample_count == b.cost_features.out_of_bounds_sample_count,
    "repeat/direction/thread result differs");
}

struct Relation
{
  std::size_t source;
  std::size_t target;
  Point2d start;
  Point2d end;
};

std::vector<Relation> relations(const GridGeometry & geometry)
{
  std::vector<Point2d> nodes;
  const double extent = geometry.width * geometry.resolution;
  nodes.push_back(map_local_to_world(geometry, {extent * 0.5, extent * 0.5}));
  for (double row : {0.2, 0.5, 0.8}) {
    for (double col : {0.15, 0.4, 0.7, 0.85}) {
      nodes.push_back(map_local_to_world(geometry, {extent * col, extent * row}));
    }
  }
  std::vector<Relation> result;
  for (std::size_t source = 0; source <= 12; ++source) {
    for (std::size_t target = 1; target <= 12; ++target) {
      if (source != target) {
        result.push_back({source, target, nodes[source], nodes[target]});
      }
    }
  }
  check(result.size() == 144, "expected 144 non-self relations");
  return result;
}

RiskFeatureResult run(
  const ValidatedOccupancyGrid & occupancy, const ValidatedCostGrid & cost,
  const Relation & relation, double radius, FastCorridorWorkspace & workspace)
{
  return compute_corridor_risk(
    occupancy, cost, relation.start, relation.end, radius, 65, kWeights, workspace);
}

RiskFeatureResult local_run(
  const ValidatedOccupancyGrid & occupancy, const ValidatedCostGrid & cost,
  Point2d start, Point2d end, double radius, FastCorridorWorkspace & workspace)
{
  return run(occupancy, cost, {0, 1,
      map_local_to_world(occupancy.geometry(), start),
      map_local_to_world(occupancy.geometry(), end)}, radius, workspace);
}

std::ofstream csv(const std::filesystem::path & path)
{
  std::ofstream result(path);
  check(result.good(), "cannot open output " + path.string());
  result.exceptions(std::ios::badbit | std::ios::failbit);
  result << std::setprecision(17);
  return result;
}

void risk_row(
  std::ostream & out, const std::string & id, const Relation & relation,
  const RiskFeatureResult & result)
{
  out << kLabel << ',' << id << ',' << relation.source << ',' << relation.target << ','
      << relation.start.x << ',' << relation.start.y << ',' << relation.end.x << ','
      << relation.end.y << ','
      << (result.corridor.status == CorridorStatus::VALID ? "VALID" : "TRUNCATED") << ','
      << status_name(result.status) << ',' << result.corridor_cell_count << ',';
  optional_csv(out, result.occupied_ratio); out << ',';
  optional_csv(out, result.unknown_ratio); out << ',';
  optional_csv(out, result.cost_exposure); out << ',';
  optional_csv(out, result.risk_score); out << ',' << result.valid_cost_sample_count << ',';
  optional_csv(out, result.cost_sample_coverage);
  out << ',' << result.diagnostic << '\n';
}

void integration(const std::filesystem::path & directory)
{
  const GridGeometry geometry{60, 60, 0.5, {5.0, -17.0}, 0.3};
  const GridGeometry cost_geometry{90, 90, 0.4, {-1.0, -22.0}, 0.07};
  std::vector<std::int8_t> occupied(3600, 0);
  for (std::size_t row = 0; row < 60; ++row) {
    for (std::size_t col = 0; col < 60; ++col) {
      if (col >= 25 && col < 34 && row >= 10 && row < 50) {
        occupied[row * 60 + col] = 100;
      } else if (row >= 40 && col >= 35) {
        occupied[row * 60 + col] = -1;
      }
    }
  }
  std::vector<std::uint8_t> costs(8100);
  for (std::size_t row = 0; row < 90; ++row) {
    for (std::size_t col = 0; col < 90; ++col) {
      costs[row * 90 + col] = (col >= 60 && row >= 40) ? 255 :
        static_cast<std::uint8_t>((col / 15) * 40);
    }
  }
  const ValidatedOccupancyGrid occupancy(geometry, occupied);
  const ValidatedCostGrid cost(cost_geometry, costs);
  auto metadata = csv(directory / "TAG_CH2_A4_SNAPSHOT.csv");
  metadata << "snapshot,map,width,height,resolution,origin_x,origin_y,yaw,half_width,"
           << "threshold,alpha_occ,alpha_unk,alpha_cost\n";
  for (const auto & entry : std::vector<std::pair<std::string, GridGeometry>>{
      {"occupancy", geometry}, {"cost", cost_geometry}})
  {
    const auto & grid = entry.second;
    metadata << kLabel << ',' << entry.first << ',' << grid.width << ',' << grid.height << ','
             << grid.resolution << ',' << grid.origin.x << ',' << grid.origin.y << ','
             << grid.yaw << ",0.6,65,0.4,0.2,0.4\n";
  }
  const auto edges = relations(geometry);
  std::vector<RiskFeatureResult> results;
  FastCorridorWorkspace workspace;
  auto output = csv(directory / "TAG_CH2_A4_RELATIONS.csv");
  output << "snapshot,relation_id,source,target,start_x,start_y,end_x,end_y,corridor_status,"
         << "risk_status,corridor_cells,rho_occ,rho_unk,rho_cost,risk,valid_cost_samples,"
         << "cost_coverage,diagnostic\n";
  std::map<std::string, std::size_t> counts;
  for (const auto & edge : edges) {
    auto result = run(occupancy, cost, edge, 0.6, workspace);
    const auto reference = generate_corridor_bruteforce(
      geometry, edge.start, edge.end, 0.6);
    check(result.corridor.status == reference.status &&
      result.corridor.cell_indices == reference.cell_indices,
      "integration corridor differs from brute-force reference");
    ++counts[status_name(result.status)];
    risk_row(output, std::to_string(results.size()), edge, result);
    results.push_back(std::move(result));
  }
  for (std::size_t i = 0; i < edges.size(); ++i) {
    equal(results[i], run(occupancy, cost, edges[i], 0.6, workspace));
    const Relation reverse{edges[i].target, edges[i].source, edges[i].end, edges[i].start};
    equal(results[i], run(occupancy, cost, reverse, 0.6, workspace));
  }
  // Each worker owns its workspace and reads immutable snapshots only.
  std::vector<std::future<void>> threads;
  for (std::size_t worker = 0; worker < 4; ++worker) {
    threads.push_back(std::async(std::launch::async, [&, worker]() {
      FastCorridorWorkspace thread_workspace;
      for (std::size_t i = worker; i < edges.size(); i += 4) {
        equal(results[i], run(occupancy, cost, edges[i], 0.6, thread_workspace));
      }
    }));
  }
  for (auto & thread : threads) {thread.get();}

  auto cases = csv(directory / "TAG_CH2_A4_STATES.csv");
  cases << "snapshot,case,status,corridor_cells,rho_occ,rho_unk,rho_cost,risk,valid_samples,coverage,reason\n";
  const GridGeometry small{5, 5, 1.0, {0, 0}, 0};
  const ValidatedOccupancyGrid free_map(small, std::vector<std::int8_t>(25, 0));
  const ValidatedCostGrid free_cost(small, std::vector<std::uint8_t>(25, 0));
  auto save = [&](const std::string & name, RiskFeatureResult result, RiskFeatureStatus status) {
      check(result.status == status, "wrong targeted state: " + name);
      check(result.risk_score.has_value() == (status == RiskFeatureStatus::VALID),
        "missing risk converted to valid score: " + name);
      cases << kLabel << ',' << name << ',' << status_name(status) << ','
            << result.corridor_cell_count << ',';
      optional_csv(cases, result.occupied_ratio); cases << ',';
      optional_csv(cases, result.unknown_ratio); cases << ',';
      optional_csv(cases, result.cost_exposure); cases << ',';
      optional_csv(cases, result.risk_score); cases << ',' << result.valid_cost_sample_count << ',';
      optional_csv(cases, result.cost_sample_coverage);
      cases << ',' << result.diagnostic << '\n';
      ++counts[status_name(status)];
      return result;
    };
  auto zero = save("true_zero", local_run(free_map, free_cost,
      {1.5, 2.5}, {3.5, 2.5}, 0, workspace), RiskFeatureStatus::VALID);
  check(zero.risk_score == 0.0, "true zero risk failed");
  save("truncated", local_run(free_map, free_cost,
      {0.1, 2.5}, {3.5, 2.5}, 0.2, workspace), RiskFeatureStatus::TRUNCATED);
  save("empty", local_run(free_map, free_cost,
      {1.1, 1.1}, {1.1, 1.1}, 0.01, workspace), RiskFeatureStatus::EMPTY_CORRIDOR);
  save("no_valid_cost", local_run(free_map,
      ValidatedCostGrid(small, std::vector<std::uint8_t>(25, 255)),
      {1.5, 2.5}, {3.5, 2.5}, 0, workspace), RiskFeatureStatus::NO_VALID_COST);
  save("no_valid_cost_zero_cost_weight", compute_corridor_risk(free_map,
      ValidatedCostGrid(small, std::vector<std::uint8_t>(25, 255)),
      {1.5, 2.5}, {3.5, 2.5}, 0, 65, {0.4, 0.6, 0}, workspace),
    RiskFeatureStatus::NO_VALID_COST);
  const GridGeometry partial{2, 5, 1, {1, 0}, 0};
  auto partial_result = save("partial_cost", local_run(free_map,
      ValidatedCostGrid(partial, std::vector<std::uint8_t>(10, 127)),
      {1.5, 2.5}, {3.5, 2.5}, 0, workspace), RiskFeatureStatus::VALID);
  check(partial_result.cost_sample_coverage == 2.0 / 3.0, "partial coverage failed");

  bool rejected = false;
  try {
    compute_corridor_risk(free_map, free_cost, {1.5, 2.5}, {3.5, 2.5},
      0, 65, {-0.1, 0.5, 0.6}, workspace);
  } catch (const std::invalid_argument & error) {
    rejected = true;
    cases << kLabel << ",invalid_weights,REJECTED,,,,,,,," << error.what() << '\n';
    ++counts["REJECTED_WEIGHT"];
  }
  check(rejected, "invalid weights were accepted");
  auto bad_corridor = zero.corridor;
  bad_corridor.geometry.origin.x += 1;
  rejected = false;
  try {
    compute_occupancy_features(free_map, bad_corridor, 65);
  } catch (const std::invalid_argument & error) {
    rejected = true;
    cases << kLabel << ",geometry_mismatch,REJECTED,,,,,,,," << error.what() << '\n';
    ++counts["REJECTED_GEOMETRY"];
  }
  check(rejected, "same-count geometry mismatch was accepted");
  rejected = false;
  try {
    compute_navigation_cost_exposure(small, bad_corridor, free_cost);
  } catch (const std::invalid_argument &) {rejected = true;}
  check(rejected, "cost module accepted geometry mismatch");

  // Same-size different-shape reconfiguration, then return to the original grid.
  for (const auto & shape : std::vector<GridGeometry>{
      {13, 17, 0.5, {3, -1}, 0.3}, {17, 13, 0.5, {3, -1}, -1.2},
      {19, 11, 0.5, {-2, 4}, 0.07}})
  {
    ValidatedOccupancyGrid changed(shape, std::vector<std::int8_t>(grid_cell_count(shape), 0));
    ValidatedCostGrid changed_cost(shape, std::vector<std::uint8_t>(grid_cell_count(shape), 0));
    auto reused = local_run(changed, changed_cost, {1.25, 1.25}, {4.25, 3.25}, 0.2, workspace);
    FastCorridorWorkspace fresh;
    equal(reused, local_run(changed, changed_cost, {1.25, 1.25}, {4.25, 3.25}, 0.2, fresh));
  }
  equal(zero, local_run(free_map, free_cost, {1.5, 2.5}, {3.5, 2.5}, 0, workspace));
  auto content_change = local_run(
    ValidatedOccupancyGrid(small, std::vector<std::int8_t>(25, 100)),
    ValidatedCostGrid(small, std::vector<std::uint8_t>(25, 254)),
    {1.5, 2.5}, {3.5, 2.5}, 0, workspace);
  check(content_change.corridor.cell_indices == zero.corridor.cell_indices &&
    content_change.occupied_ratio == 1.0 && content_change.cost_exposure == 1.0 &&
    content_change.risk_score == 0.8, "same-geometry content update was not reflected");
  FastCorridorWorkspace wrap(small, std::numeric_limits<std::uint32_t>::max() - 1);
  for (std::size_t i = 0; i < 3; ++i) {
    equal(zero, local_run(free_map, free_cost, {1.5, 2.5}, {3.5, 2.5}, 0, wrap));
  }
  check(wrap.generation() == 2, "stamp generation rollover failed");
  auto summary = csv(directory / "TAG_CH2_A4_STATUS_COUNTS.csv");
  summary << "snapshot,status,count\n";
  for (const auto & entry : counts) {
    summary << kLabel << ',' << entry.first << ',' << entry.second << '\n';
  }
  std::cout << "144 relations + reverse/repeat/reference checks; 4 independent workspaces; "
            << "resize/content/rollover and all missing states passed\n";
}

double microseconds(Clock::time_point begin, Clock::time_point end)
{
  return std::chrono::duration<double, std::micro>(end - begin).count();
}

std::size_t retained_payload(const RiskFeatureResult & result)
{
  return sizeof(result) + result.corridor.cell_indices.capacity() * sizeof(std::size_t) +
    result.cost_features.mapped_cost_indices.capacity() * sizeof(std::optional<std::size_t>) +
    result.diagnostic.capacity() + 1;
}

void benchmark(const std::filesystem::path & directory)
{
  auto raw = csv(directory / "TAG_CH2_A4_PERFORMANCE_RAW.csv");
  raw << "snapshot,size,mode,iteration,stage,microseconds,relations,supercover_cells,"
      << "expansion_attempts,unique_candidates,final_cells,stamp_bytes,offset_payload_bytes,"
      << "index_capacity_bytes,mapping_capacity_bytes,retained_result_bytes\n";
  auto summary = csv(directory / "TAG_CH2_A4_PERFORMANCE_SUMMARY.csv");
  summary << "size,mode,stage,samples,mean_us,median_us,p95_us,min_us,max_us\n";
  volatile double fusion_sink = 0;
  for (std::size_t size : {100U, 500U, 1000U}) {
    const GridGeometry geometry{size, size, 0.1, {5, -17}, 0.3};
    std::vector<std::int8_t> occupancy_data(size * size, 0);
    std::vector<std::uint8_t> cost_data(size * size, 0);
    for (std::size_t i = 0; i < size * size; ++i) {
      occupancy_data[i] = i % 7 == 0 ? -1 : (i % 11 == 0 ? 100 : 0);
      cost_data[i] = static_cast<std::uint8_t>(i % 256);
    }
    std::map<std::pair<std::string, std::string>, std::vector<double>> samples;
    auto record = [&](const std::string & mode, std::size_t iteration,
        const std::string & stage, double us, std::size_t count,
        const FastCorridorWorkspace & workspace,
        const std::vector<RiskFeatureResult> & results) {
        std::size_t lines = 0, attempts = 0, candidates = 0, final = 0;
        std::size_t index_bytes = 0, mapped_bytes = 0, retained = 0;
        for (const auto & result : results) {
          lines += result.corridor.statistics.supercover_cell_count;
          attempts += result.corridor.statistics.expansion_attempt_count;
          candidates += result.corridor.statistics.unique_candidate_count;
          final += result.corridor.cell_indices.size();
          index_bytes += result.corridor.cell_indices.capacity() * sizeof(std::size_t);
          mapped_bytes += result.cost_features.mapped_cost_indices.capacity() *
            sizeof(std::optional<std::size_t>);
          retained += retained_payload(result);
        }
        raw << kLabel << ',' << size << ',' << mode << ',' << iteration << ',' << stage << ','
            << us << ',' << count << ',' << lines << ',' << attempts << ',' << candidates << ','
            << final << ',' << workspace.stamp_memory_bytes() << ','
            << workspace.offset_cache_payload_bytes() << ',' << index_bytes << ','
            << mapped_bytes << ',' << retained << '\n';
        samples[{mode, stage}].push_back(us);
      };
    FastCorridorWorkspace unused;
    for (std::size_t i = 0; i < 12; ++i) {
      const auto begin = Clock::now();
      ValidatedOccupancyGrid occ(geometry, occupancy_data);
      ValidatedCostGrid cost(geometry, cost_data);
      const auto end = Clock::now();
      record("one_time", i, "map_construction_validation", microseconds(begin, end),
        0, unused, {});
    }
    const ValidatedOccupancyGrid occupancy(geometry, occupancy_data);
    const ValidatedCostGrid cost(geometry, cost_data);
    const auto edges = relations(geometry);
    // Full API single and batch: cold caches recreated per sample; warm caches
    // primed once outside timing. Capturing results/sorting is included; CSV I/O
    // and destruction of the previous sample are excluded.
    for (const std::string mode : {"cold", "warm"}) {
      for (const std::size_t relation_count : {1U, 144U}) {
        FastCorridorWorkspace warm_workspace;
        if (mode == "warm") {
          for (std::size_t j = 0; j < relation_count; ++j) {
            (void)run(occupancy, cost, edges[j], 0.2, warm_workspace);
          }
        }
        std::vector<RiskFeatureResult> baseline;
        for (std::size_t i = 0; i < 12; ++i) {
          FastCorridorWorkspace cold_workspace;
          auto & workspace = mode == "cold" ? cold_workspace : warm_workspace;
          std::vector<RiskFeatureResult> results;
          const auto begin = Clock::now();
          results.reserve(relation_count);
          for (std::size_t j = 0; j < relation_count; ++j) {
            results.push_back(run(occupancy, cost, edges[j], 0.2, workspace));
          }
          const auto end = Clock::now();
          if (baseline.empty()) {
            baseline = results;
          } else {
            for (std::size_t j = 0; j < relation_count; ++j) {equal(baseline[j], results[j]);}
          }
          record(mode, i, relation_count == 1 ? "single_total" : "batch_total",
            microseconds(begin, end), relation_count, workspace, results);
        }
      }
    }
    for (const std::string mode : {"cold", "warm"}) {
      FastCorridorWorkspace warm_workspace;
      (void)run(occupancy, cost, edges[0], 0.2, warm_workspace);
      for (std::size_t i = 0; i < 12; ++i) {
        FastCorridorWorkspace cold_workspace;
        auto & workspace = mode == "cold" ? cold_workspace : warm_workspace;
        const auto a = Clock::now();
        auto corridor = generate_corridor_fast(
          geometry, edges[0].start, edges[0].end, 0.2, workspace);
        const auto b = Clock::now();
        const auto occupancy_result = compute_occupancy_features(occupancy, corridor, 65);
        const auto c = Clock::now();
        const auto cost_result = compute_navigation_cost_exposure(geometry, corridor, cost);
        const auto d = Clock::now();
        check(occupancy_result.occupied_ratio && occupancy_result.unknown_ratio &&
          cost_result.cost_exposure, "benchmark input has missing features");
        // Time only the published formula, batched to overcome clock granularity;
        // not a replacement feature/risk implementation.
        constexpr std::size_t fusion_repetitions = 10000;
        const volatile double occupied_ratio = *occupancy_result.occupied_ratio;
        const volatile double unknown_ratio = *occupancy_result.unknown_ratio;
        const volatile double cost_exposure = *cost_result.cost_exposure;
        const auto e = Clock::now();
        for (std::size_t repeat = 0; repeat < fusion_repetitions; ++repeat) {
          fusion_sink = kWeights.occupied * occupied_ratio +
            kWeights.unknown * unknown_ratio +
            kWeights.navigation_cost * cost_exposure;
        }
        const auto f = Clock::now();
        record(mode, i, "corridor", microseconds(a, b), 1, workspace, {});
        record(mode, i, "occupancy_unknown", microseconds(b, c), 1, workspace, {});
        record(mode, i, "navigation_cost", microseconds(c, d), 1, workspace, {});
        record(mode, i, "fusion_formula_per_call", microseconds(e, f) / fusion_repetitions,
          1, workspace, {});
      }
    }
    for (auto & entry : samples) {
      auto & values = entry.second;
      std::sort(values.begin(), values.end());
      const double mean = std::accumulate(values.begin(), values.end(), 0.0) / values.size();
      const double median = (values[values.size() / 2 - 1] + values[values.size() / 2]) / 2;
      const std::size_t p95 = static_cast<std::size_t>(std::ceil(0.95 * values.size())) - 1;
      summary << size << ',' << entry.first.first << ',' << entry.first.second << ','
              << values.size() << ',' << mean << ',' << median << ',' << values[p95] << ','
              << values.front() << ',' << values.back() << '\n';
    }
    std::cout << "performance size=" << size << ": 12 samples per stage/mode complete\n";
  }
  check(std::isfinite(fusion_sink), "fusion benchmark failed");
}
}  // namespace

int main(int argc, char ** argv)
{
  std::filesystem::path directory = argc > 1 ? argv[1] : "tag_ch2_a4_artifacts";
  try {
    std::filesystem::create_directories(directory);
    integration(directory);
    if (argc > 2 && std::string(argv[2]) == "--benchmark") {benchmark(directory);}
    std::cout << "A4 integration validation passed; " << kLabel << '\n';
    return 0;
  } catch (const std::exception & error) {
    std::ofstream failure(directory / "TAG_CH2_A4_FAILURE.txt");
    failure << "Fixed reproduction: rerun test_tag_ch2_integration with the same arguments.\n"
            << error.what() << '\n';
    std::cerr << "A4 failure: " << error.what() << '\n';
    return 1;
  }
}
