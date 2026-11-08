#pragma once

#include "tag_ch2_path_refinement/tag_ch2_candidate_contract.hpp"

#include <frontier_exploration_ros2/msg/tag_ch2_frontier_batch.hpp>

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace tag_ch2::ros_adapter
{

enum class FormalCandidateSourceTrustStatus
{
  VERIFIED_MAIN_EXPLORER,
  REJECTED
};

enum class FrontierBatchAdaptStatus
{
  VALID,
  INVALID_SCHEMA,
  INVALID_SOURCE,
  INVALID_REVISION,
  INVALID_IDENTITY,
  INVALID_EVENT_OR_OUTCOME,
  INVALID_SUPPRESSION_EVIDENCE,
  INVALID_FRAME_OR_TIME,
  INVALID_ROBOT_POSE,
  INVALID_GENERATION,
  INVALID_PARAMETER_FINGERPRINT,
  INVALID_CANDIDATE_SEQUENCE
};

struct FrontierBatchAdapterConfig
{
  std::uint32_t expected_schema_version{2U};
  std::uint32_t expected_parameter_schema_version{1U};
  std::string required_source_kind{"MAIN_FRONTIER_EXPLORER_POST_SUPPRESSION"};
  std::vector<std::string> accepted_source_revisions;
};

struct AdaptedFrontierBatch
{
  const CandidateBatchMetadata metadata;
  const FrozenRobotPoseInput robot_pose;
  const std::vector<CandidateInput> candidates;
  const FormalCandidateSourceTrustStatus source_trust;
  const std::int64_t header_timestamp_ns;
  const std::uint32_t candidates_before_suppression;
  const std::uint32_t candidates_after_suppression;
  // Deep-copied schema-2 evidence preserves every exported source field while
  // the normalized contract deliberately leaves source_id absent.
  const std::shared_ptr<const frontier_exploration_ros2::msg::TagCh2FrontierBatch>
    source_message;
};

struct FrontierBatchAdaptResult
{
  FrontierBatchAdaptStatus status{FrontierBatchAdaptStatus::INVALID_SCHEMA};
  std::shared_ptr<const AdaptedFrontierBatch> batch;
  std::string reason;
};

struct FrontierBatchObservation
{
  std::shared_ptr<const AdaptedFrontierBatch> latest;
  std::uint64_t receive_count{};
};

FrontierBatchAdaptResult adapt_frontier_batch(
  const frontier_exploration_ros2::msg::TagCh2FrontierBatch & message,
  const FrontierBatchAdapterConfig & config);

// Must remain byte-for-byte equivalent to the audited explorer's
// candidate_export_parameter_fingerprint() canonicalization and FNV-1a hash.
std::uint64_t formal_candidate_parameter_fingerprint(
  const frontier_exploration_ros2::msg::TagCh2FrontierExportParameters & parameters);

// Callback-facing holder. It accepts only strictly newer batch_id values in an
// unchanged session; a new nonblank session starts an independent sequence.
class FrontierBatchStore
{
public:
  explicit FrontierBatchStore(FrontierBatchAdapterConfig config);
  FrontierBatchAdaptResult receive(
    const frontier_exploration_ros2::msg::TagCh2FrontierBatch & message);
  std::shared_ptr<const AdaptedFrontierBatch> latest() const;
  std::uint64_t receive_count() const;
  FrontierBatchObservation observe() const;

private:
  const FrontierBatchAdapterConfig config_;
  mutable std::mutex mutex_;
  std::uint64_t receive_count_{};
  std::shared_ptr<const AdaptedFrontierBatch> latest_;
};

const char * to_string(FrontierBatchAdaptStatus status) noexcept;

}  // namespace tag_ch2::ros_adapter
