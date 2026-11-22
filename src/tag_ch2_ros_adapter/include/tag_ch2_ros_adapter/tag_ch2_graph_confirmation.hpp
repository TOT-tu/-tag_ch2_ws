#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace tag_ch2::ros_adapter
{

struct GraphPublisherIdentity
{
  std::string node_name;
  std::string node_namespace;
  std::string topic_type;
  std::string reliability;
  std::string durability;
  std::vector<std::uint8_t> gid;
};

struct GraphServiceIdentity
{
  std::size_t get_costmap_services{};
  std::size_t clear_services{};
  std::size_t send_goal_services{};
  bool get_costmap_owned{};
  bool clear_owned{};
  bool send_goal_owned{};
};

struct GraphObservation
{
  std::vector<GraphPublisherIdentity> publishers;
  GraphServiceIdentity services;
};

struct GraphExpectation
{
  GraphPublisherIdentity publisher;
};

enum class GraphObservationStatus
{
  GRAPH_NOT_YET_DISCOVERED,
  GRAPH_VALID,
  GRAPH_DUPLICATE_SOURCE,
  GRAPH_SOURCE_IDENTITY_MISMATCH,
  GRAPH_SERVICE_IDENTITY_MISMATCH
};

struct GraphConfirmationConfig
{
  std::chrono::milliseconds timeout{3000};
  std::chrono::milliseconds observation_interval{50};
  std::size_t minimum_stable_observations{2};
  std::chrono::milliseconds minimum_stable_separation{100};
};

struct TimedGraphObservation
{
  std::chrono::milliseconds elapsed{};
  GraphObservation observation;
};

struct GraphConfirmationResult
{
  std::string status;
  std::size_t observation_count{};
  std::chrono::milliseconds elapsed{};
  std::string final_reason;
};

GraphObservationStatus classify_graph_observation(
  const GraphObservation & observation, const GraphExpectation & expectation);

GraphConfirmationResult confirm_graph_observations(
  const std::vector<TimedGraphObservation> & observations,
  const GraphExpectation & expectation, const GraphConfirmationConfig & config);

}  // namespace tag_ch2::ros_adapter
