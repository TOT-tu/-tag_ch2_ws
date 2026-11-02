#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace tag_ch2
{

constexpr double kInfinity = std::numeric_limits<double>::infinity();
constexpr double kDefaultEpsilon = 1.0e-9;

struct Edge
{
  std::size_t source{};
  std::size_t target{};

  bool operator==(const Edge & other) const
  {
    return source == other.source && target == other.target;
  }

  bool operator<(const Edge & other) const
  {
    return std::tie(source, target) < std::tie(other.source, other.target);
  }
};

struct SnapshotToken
{
  std::uint64_t map_version{};
  std::uint64_t candidate_version{};
  std::uint64_t parameter_version{};

  bool operator==(const SnapshotToken & other) const
  {
    return map_version == other.map_version &&
           candidate_version == other.candidate_version &&
           parameter_version == other.parameter_version;
  }

  bool operator!=(const SnapshotToken & other) const {return !(*this == other);}
};

class CostMatrix
{
public:
  explicit CostMatrix(std::size_t candidate_count, double fill = kInfinity)
  : candidate_count_(candidate_count),
    values_((candidate_count + 1U) * (candidate_count + 1U), fill)
  {
    for (std::size_t i = 0; i <= candidate_count_; ++i) {
      (*this)(i, i) = 0.0;
    }
  }

  std::size_t candidate_count() const {return candidate_count_;}
  std::size_t node_count() const {return candidate_count_ + 1U;}

  double & operator()(std::size_t source, std::size_t target)
  {
    validate_node(source);
    validate_node(target);
    return values_[source * node_count() + target];
  }

  double operator()(std::size_t source, std::size_t target) const
  {
    validate_node(source);
    validate_node(target);
    return values_[source * node_count() + target];
  }

private:
  void validate_node(std::size_t node) const
  {
    if (node > candidate_count_) {
      throw std::out_of_range("cost-matrix node index is out of range");
    }
  }

  std::size_t candidate_count_;
  std::vector<double> values_;
};

inline bool approximately_equal(double lhs, double rhs, double epsilon = kDefaultEpsilon)
{
  if (std::isinf(lhs) || std::isinf(rhs)) {
    return std::isinf(lhs) && std::isinf(rhs) && std::signbit(lhs) == std::signbit(rhs);
  }
  return std::abs(lhs - rhs) <= epsilon;
}

}  // namespace tag_ch2
