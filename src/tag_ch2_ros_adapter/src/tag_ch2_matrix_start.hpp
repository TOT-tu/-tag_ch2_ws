#pragma once

#include <algorithm>
#include "tag_ch2_path_refinement/tag_ch2_grid_geometry.hpp"
#include <chrono>
#include <cstdint>
#include <optional>

namespace tag_ch2::ros_adapter
{
// Scheduling hint only. Neither geometry equality nor elapsed time admits a map.
class MatrixStart
{
public:
  using Time = std::chrono::steady_clock::time_point;
  enum class Action {PROCEED, WAIT, ALIGNED, EXPIRED, RESET};

  void note_change(Time when, std::uint64_t epoch)
  {
    change_ = when;
    change_epoch_ = epoch;
  }

  void begin(Time received, Time::duration preparation)
  {
    deadline_ = received + std::min(preparation / 2, Time::duration(std::chrono::milliseconds(400)));
    waiting_epoch_.reset();
    decided_ = false;
  }

  Action check(bool full, Time now, std::uint64_t epoch, Time cost_received,
    const GridGeometry & occupancy, const GridGeometry & cost)
  {
    if (!full || decided_) {return Action::PROCEED;}
    const bool aligned = grid_geometry_exactly_equal(occupancy, cost);
    if (!waiting_epoch_) {
      if (!change_ || epoch != change_epoch_ || now < *change_ ||
        now - *change_ > std::chrono::seconds(1) || cost_received >= *change_ ||
        aligned || occupancy.resolution != cost.resolution || now >= deadline_)
      {
        decided_ = true;
        return Action::PROCEED;
      }
      waiting_epoch_ = epoch;
    }
    if (*waiting_epoch_ != epoch) {return Action::RESET;}
    if (now < deadline_ && !aligned) {return Action::WAIT;}
    decided_ = true;
    return now >= deadline_ ? Action::EXPIRED : Action::ALIGNED;
  }

private:
  std::optional<Time> change_;
  std::uint64_t change_epoch_{};
  Time deadline_{};
  std::optional<std::uint64_t> waiting_epoch_;
  bool decided_{false};
};
}  // namespace tag_ch2::ros_adapter
