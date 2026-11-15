#pragma once
#include "tag_ch2_ros_adapter/tag_ch2_decision_ros_bridge.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_query_configuration.hpp"
#include <filesystem>
#include <functional>
#include <string>

namespace tag_ch2::ros_adapter
{
struct FixedProblemExportResult
{
  bool success{};
  bool newly_published{};
  std::string problem_id;
  std::filesystem::path directory;
  std::string reason;
  bool frozen_roundtrip_verified{};
};

// The caller captures and observes currency on the ROS thread, then passes
// immutable retained objects to one bounded disk worker. No ROS reads/actions.
FixedProblemExportResult export_fixed_problem(
  const RosFrozenDecisionBundle & bundle,
  const FrozenQueryConfiguration & configuration,
  const RosCurrencyBridgeResult & freeze_currency,
  const std::filesystem::path & output_root,
  const std::filesystem::path & validator_script,
  const std::function<void()> & before_publish = {});
}  // namespace tag_ch2::ros_adapter
