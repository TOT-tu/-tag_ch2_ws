#include "tag_ch2_path_refinement/tag_ch2_risk_features.hpp"
#include <array>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace tag_ch2;
template<typename T>
std::vector<T> read_grid(const std::string & file, size_t count)
{
  std::ifstream input(file, std::ios::binary);
  std::vector<T> data(count);
  if (!input.read(reinterpret_cast<char *>(data.data()), count) || input.peek() != EOF) {
    throw std::runtime_error(file);
  }
  return data;
}

int main(int argc, char ** argv)
{
  if (argc != 2) {return 2;}
  const std::string root = std::string(argv[1]) + "/";
  std::ifstream cases(root + "cases");
  FastCorridorWorkspace workspace;
  std::cout << "decision,repeat,ns,valid,truncated,empty,no_valid_cost\n";
  for (int id = 5; id <= 10; ++id) {
    GridGeometry grid{};
    std::array<Point2d, 5> points{};
    int index;
    cases >> index >> grid.width >> grid.height >> grid.resolution >> grid.origin.x >> grid.origin.y;
    for (auto & point : points) {cases >> point.x >> point.y;}
    if (!cases || index != id) {return 3;}
    const auto count = grid_cell_count(grid);
    ValidatedOccupancyGrid occ(grid, read_grid<std::int8_t>(root + "occupancy", count));
    ValidatedCostGrid cost(grid, read_grid<std::uint8_t>(root + std::to_string(id), count));
    for (int rep = -5; rep < 100; ++rep) {
      std::array<int, 4> counts{};
      std::vector<RiskFeatureResult> results;
      results.reserve(16);
      const auto start = std::chrono::steady_clock::now();
      for (size_t i = 0; i < points.size(); ++i) {
        for (size_t j = 1; j < points.size(); ++j) {
          if (i != j) {
            results.push_back(compute_corridor_risk(
              occ, cost, points[i], points[j], 0.5, 65, {0.4, 0.2, 0.4}, workspace));
          }
        }
      }
      const auto dt = std::chrono::steady_clock::now() - start;
      for (const auto & result : results) {
        ++counts.at(static_cast<size_t>(result.status));
      }
      if (rep >= 0) {
        std::cout << id << ',' << rep << ',' <<
          std::chrono::duration_cast<std::chrono::nanoseconds>(dt).count();
        for (int n : counts) {std::cout << ',' << n;}
        std::cout << '\n';
      }
    }
  }
}
