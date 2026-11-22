#include "tag_ch2_path_refinement/tag_ch2_risk_features.hpp"

#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
using namespace tag_ch2;

struct WorkerEdge
{
  int source{};
  int target{};
  Point2d start;
  Point2d goal;
};

void require(bool value, const std::string & message)
{
  if (!value) {throw std::runtime_error(message);}
}

double finite(double value, const std::string & field)
{
  require(std::isfinite(value), "non-finite " + field);
  return value;
}

GridGeometry read_geometry(std::istream & input, const std::string & label)
{
  std::string token;
  std::size_t width{}, height{};
  double resolution{}, origin_x{}, origin_y{}, yaw{};
  require(static_cast<bool>(input >> token >> width >> height >> resolution >> origin_x >> origin_y >> yaw),
    "missing " + label + " geometry");
  require(token == label, "unexpected geometry token");
  GridGeometry result{width, height, finite(resolution, "resolution"),
    {finite(origin_x, "origin_x"), finite(origin_y, "origin_y")}, finite(yaw, "yaw")};
  validate_grid_geometry(result);
  return result;
}

std::vector<unsigned char> read_binary(const std::string & path, std::size_t expected)
{
  std::ifstream stream(path, std::ios::binary);
  require(stream.is_open(), "binary input unavailable");
  std::vector<char> raw((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
  require(raw.size() == expected, "binary input size mismatch");
  std::vector<unsigned char> result;
  result.reserve(raw.size());
  for (const char value : raw) {
    result.push_back(static_cast<unsigned char>(value));
  }
  return result;
}

std::string status_name(RiskFeatureStatus status)
{
  switch (status) {
    case RiskFeatureStatus::VALID: return "VALID";
    case RiskFeatureStatus::TRUNCATED: return "TRUNCATED";
    case RiskFeatureStatus::EMPTY_CORRIDOR: return "EMPTY_CORRIDOR";
    case RiskFeatureStatus::NO_VALID_COST: return "NO_VALID_COST";
  }
  throw std::logic_error("unknown risk status");
}

void optional(std::ostream & output, const std::optional<double> & value)
{
  if (value) {output << *value;} else {output << '-';}
}

void optional_count(std::ostream & output, const std::optional<std::size_t> & value)
{
  if (value) {output << *value;} else {output << '-';}
}

std::string reason(RiskFeatureStatus status)
{
  switch (status) {
    case RiskFeatureStatus::VALID: return "-";
    case RiskFeatureStatus::TRUNCATED: return "CONTINUOUS_CORRIDOR_OUTSIDE_OCCUPANCY_MAP";
    case RiskFeatureStatus::EMPTY_CORRIDOR: return "EMPTY_CORRIDOR_CELL_SET";
    case RiskFeatureStatus::NO_VALID_COST: return "NO_VALID_NAVIGATION_COST_SAMPLE";
  }
  return "UNKNOWN_STATUS";
}
}  // namespace

int main(int argc, char ** argv)
{
  std::locale::global(std::locale::classic());
  std::cin.imbue(std::locale::classic());
  std::cout.imbue(std::locale::classic());
  try {
    require(argc == 4, "usage: worker REQUEST OCCUPANCY COSTMAP");
    std::ifstream input(argv[1]);
    require(input.is_open(), "request unavailable");
    input.imbue(std::locale::classic());
    std::string token;
    require(static_cast<bool>(input >> token) && token == "TAG_CH2_RISK_WORKER_V1",
      "invalid protocol header");
    const GridGeometry occupancy_geometry = read_geometry(input, "OCC");
    const GridGeometry cost_geometry = read_geometry(input, "COST");
    double half_width{}, occupied{}, unknown{}, navigation{};
    int threshold{};
    require(static_cast<bool>(input >> token >> half_width >> threshold >> occupied >> unknown >> navigation) &&
      token == "RISK", "invalid risk configuration");
    finite(half_width, "half_width"); finite(occupied, "occupied weight");
    finite(unknown, "unknown weight"); finite(navigation, "navigation weight");
    require(half_width > 0.0, "half_width must be positive");
    std::size_t edge_count{};
    require(static_cast<bool>(input >> token >> edge_count) && token == "EDGE_COUNT" && edge_count > 0U,
      "invalid edge count");
    std::vector<WorkerEdge> edges;
    edges.reserve(edge_count);
    for (std::size_t index = 0; index < edge_count; ++index) {
      WorkerEdge edge;
      require(static_cast<bool>(input >> token >> edge.source >> edge.target >> edge.start.x >> edge.start.y >>
        edge.goal.x >> edge.goal.y) && token == "EDGE", "invalid edge record");
      finite(edge.start.x, "start_x"); finite(edge.start.y, "start_y");
      finite(edge.goal.x, "goal_x"); finite(edge.goal.y, "goal_y");
      require(edge.source >= 0 && edge.target >= 0 && edge.source != edge.target,
        "invalid directed edge identity");
      edges.push_back(edge);
    }
    require(!(input >> token), "extra request fields");
    const auto occupancy_raw = read_binary(argv[2], grid_cell_count(occupancy_geometry));
    const auto cost_values = read_binary(argv[3], grid_cell_count(cost_geometry));
    std::vector<std::int8_t> occupancy_values;
    occupancy_values.reserve(occupancy_raw.size());
    for (const unsigned char value : occupancy_raw) {
      require(value == 255U || value <= 100U, "invalid occupancy byte");
      occupancy_values.push_back(value == 255U ? static_cast<std::int8_t>(-1) :
        static_cast<std::int8_t>(value));
    }
    const ValidatedOccupancyGrid occupancy_grid(occupancy_geometry, occupancy_values);
    const ValidatedCostGrid cost_grid(cost_geometry, cost_values);
    const RiskWeights weights{occupied, unknown, navigation};
    validate_risk_weights(weights);
    FastCorridorWorkspace workspace;
    std::cout << std::setprecision(17) << "TAG_CH2_RISK_RESULT_V1\n";
    for (const WorkerEdge & edge : edges) {
      const RiskFeatureResult result = compute_corridor_risk(
        occupancy_grid, cost_grid, edge.start, edge.goal, half_width, threshold, weights, workspace);
      std::cout << "RESULT " << edge.source << ' ' << edge.target << ' ' << status_name(result.status) << ' '
                << result.corridor_cell_count << ' ';
      const bool occupancy_computed = result.status == RiskFeatureStatus::VALID ||
        result.status == RiskFeatureStatus::NO_VALID_COST;
      optional_count(std::cout, occupancy_computed ?
        std::optional<std::size_t>(result.occupancy_features.occupied_cell_count) : std::nullopt);
      std::cout << ' ';
      optional_count(std::cout, occupancy_computed ?
        std::optional<std::size_t>(result.occupancy_features.unknown_cell_count) : std::nullopt);
      std::cout << ' ';
      optional(std::cout, result.occupied_ratio); std::cout << ' ';
      optional(std::cout, result.unknown_ratio); std::cout << ' ' << result.valid_cost_sample_count << ' ';
      optional(std::cout, result.cost_sample_coverage); std::cout << ' ';
      optional(std::cout, result.cost_exposure); std::cout << ' ';
      optional(std::cout, result.risk_score); std::cout << ' ';
      if (result.corridor.cell_indices.empty()) {
        std::cout << '-';
      } else {
        for (std::size_t i = 0; i < result.corridor.cell_indices.size(); ++i) {
          if (i) {std::cout << ',';}
          std::cout << result.corridor.cell_indices[i];
        }
      }
      std::cout << ' ' << reason(result.status) << '\n';
    }
    return 0;
  } catch (const std::exception & error) {
    std::cerr << "TAG_CH2_RISK_WORKER_ERROR: " << error.what() << '\n';
    return 1;
  }
}
