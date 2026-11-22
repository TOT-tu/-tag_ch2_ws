#include "tag_ch2_path_refinement/tag_ch2_cost_features.hpp"
#include "tag_ch2_path_refinement/tag_ch2_grid_geometry.hpp"

#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <locale>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
using namespace tag_ch2;
struct AuditEdge {int source{}; int target{}; Point2d start; Point2d goal;};
void require(bool value, const std::string & message) {if (!value) {throw std::runtime_error(message);}}
double finite(double value, const std::string & name)
{require(std::isfinite(value), "non-finite " + name); return value;}

GridGeometry geometry(std::istream & in, const std::string & expected)
{
  std::string token; std::size_t width{}, height{}; double resolution{}, x{}, y{}, yaw{};
  require(static_cast<bool>(in >> token >> width >> height >> resolution >> x >> y >> yaw) &&
    token == expected, "invalid geometry");
  GridGeometry result{width, height, finite(resolution, "resolution"),
    {finite(x, "origin_x"), finite(y, "origin_y")}, finite(yaw, "yaw")};
  validate_grid_geometry(result); return result;
}

std::vector<unsigned char> bytes(const std::string & path, std::size_t expected)
{
  std::ifstream stream(path, std::ios::binary); require(stream.is_open(), "binary unavailable");
  std::vector<char> raw((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
  require(raw.size() == expected, "binary size mismatch");
  std::vector<unsigned char> result; result.reserve(raw.size());
  for (char value : raw) {result.push_back(static_cast<unsigned char>(value));}
  return result;
}

void optional(std::ostream & out, const std::optional<double> & value)
{if (value) {out << *value;} else {out << '-';}}
}  // namespace

int main(int argc, char ** argv)
{
  std::locale::global(std::locale::classic()); std::cout.imbue(std::locale::classic());
  try {
    require(argc == 4, "usage: audit REQUEST OCCUPANCY COSTMAP");
    std::ifstream in(argv[1]); require(in.is_open(), "request unavailable"); in.imbue(std::locale::classic());
    std::string token; require(static_cast<bool>(in >> token) && token == "TAG_CH2_RISK_REFERENCE_AUDIT_V1",
      "invalid protocol");
    const GridGeometry occ_geometry = geometry(in, "OCC");
    const GridGeometry cost_geometry = geometry(in, "COST");
    double half_width{}, alpha_occ{}, alpha_unknown{}, alpha_cost{}; int threshold{};
    require(static_cast<bool>(in >> token >> half_width >> threshold >> alpha_occ >> alpha_unknown >> alpha_cost) &&
      token == "RISK", "invalid risk configuration");
    finite(half_width, "half_width"); finite(alpha_occ, "alpha_occ");
    finite(alpha_unknown, "alpha_unknown"); finite(alpha_cost, "alpha_cost");
    require(half_width > 0.0 && threshold >= 0 && threshold <= 100, "invalid risk configuration");
    require(alpha_occ >= 0.0 && alpha_unknown >= 0.0 && alpha_cost >= 0.0 &&
      std::abs((alpha_occ + alpha_unknown + alpha_cost) - 1.0) <= 1e-12, "invalid weights");
    std::size_t count{}; require(static_cast<bool>(in >> token >> count) && token == "EDGE_COUNT" && count > 0U,
      "invalid edge count");
    std::vector<AuditEdge> edges; edges.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
      AuditEdge edge; require(static_cast<bool>(in >> token >> edge.source >> edge.target >> edge.start.x >> edge.start.y >>
        edge.goal.x >> edge.goal.y) && token == "EDGE", "invalid edge");
      finite(edge.start.x, "start_x"); finite(edge.start.y, "start_y");
      finite(edge.goal.x, "goal_x"); finite(edge.goal.y, "goal_y");
      require(edge.source >= 0 && edge.target >= 0 && edge.source != edge.target, "invalid edge identity");
      edges.push_back(edge);
    }
    require(!(in >> token), "extra request fields");
    const auto occ_raw = bytes(argv[2], grid_cell_count(occ_geometry));
    const auto cost_raw = bytes(argv[3], grid_cell_count(cost_geometry));
    std::vector<std::int8_t> occupancy; occupancy.reserve(occ_raw.size());
    for (unsigned char value : occ_raw) {
      require(value == 255U || value <= 100U, "invalid occupancy byte");
      occupancy.push_back(value == 255U ? static_cast<std::int8_t>(-1) : static_cast<std::int8_t>(value));
    }
    const ValidatedCostGrid cost_grid(cost_geometry, cost_raw);
    FastCorridorWorkspace workspace;
    std::cout << std::setprecision(17) << "TAG_CH2_RISK_REFERENCE_RESULT_V1\n";
    for (const AuditEdge & edge : edges) {
      const CorridorReferenceResult reference = generate_corridor_bruteforce(
        occ_geometry, edge.start, edge.goal, half_width);
      const FastCorridorResult accelerated = generate_corridor_fast(
        occ_geometry, edge.start, edge.goal, half_width, workspace);
      require(reference.status == CorridorStatus::VALID, "reference corridor truncated");
      std::size_t occupied{}, unknown{};
      for (std::size_t index : reference.cell_indices) {
        const std::int8_t value = occupancy.at(index);
        if (value == -1) {++unknown;} else if (value >= threshold) {++occupied;}
      }
      FastCorridorResult reference_adapter;
      reference_adapter.status = reference.status;
      reference_adapter.cell_indices = reference.cell_indices;
      reference_adapter.grid_cell_count = reference.grid_cell_count;
      reference_adapter.geometry = reference.geometry;
      const CostFeatureResult cost = compute_navigation_cost_exposure(
        occ_geometry, reference_adapter, cost_grid);
      const std::size_t corridor = reference.cell_indices.size(); require(corridor > 0U, "empty reference corridor");
      const double rho_occ = static_cast<double>(occupied) / static_cast<double>(corridor);
      const double rho_unknown = static_cast<double>(unknown) / static_cast<double>(corridor);
      const double coverage = static_cast<double>(cost.valid_cost_sample_count) /
        static_cast<double>(corridor);
      std::optional<double> risk;
      if (cost.cost_exposure) {risk = alpha_occ * rho_occ + alpha_unknown * rho_unknown + alpha_cost * *cost.cost_exposure;}
      std::cout << "RESULT " << edge.source << ' ' << edge.target << ' '
                << (reference.cell_indices == accelerated.cell_indices ? "MATCH" : "MISMATCH") << ' '
                << corridor << ' ' << occupied << ' ' << unknown << ' ' << cost.valid_cost_sample_count << ' '
                << rho_occ << ' ' << rho_unknown << ' ' << coverage << ' ';
      optional(std::cout, cost.cost_exposure); std::cout << ' '; optional(std::cout, risk); std::cout << ' ';
      for (std::size_t i = 0; i < reference.cell_indices.size(); ++i) {
        if (i) {std::cout << ',';} std::cout << reference.cell_indices[i];
      }
      std::cout << '\n';
    }
    return 0;
  } catch (const std::exception & error) {
    std::cerr << "TAG_CH2_RISK_REFERENCE_AUDIT_ERROR: " << error.what() << '\n'; return 1;
  }
}
