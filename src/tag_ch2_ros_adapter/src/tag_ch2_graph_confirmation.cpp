#include "tag_ch2_ros_adapter/tag_ch2_graph_confirmation.hpp"

#include <algorithm>

namespace tag_ch2::ros_adapter
{
namespace
{
bool endpoint_match(const GraphPublisherIdentity & actual, const GraphPublisherIdentity & expected)
{
  return actual.topic_type == expected.topic_type && actual.reliability == expected.reliability &&
    actual.durability == expected.durability && actual.gid == expected.gid;
}

bool services_valid(const GraphServiceIdentity & services)
{
  return services.get_costmap_services == 1U && services.clear_services == 1U &&
    services.send_goal_services == 1U && services.get_costmap_owned && services.clear_owned &&
    services.send_goal_owned && services.get_costmap_discovered && services.clear_discovered &&
    services.send_goal_discovered && !services.get_costmap_identity_conflict &&
    !services.clear_identity_conflict && !services.send_goal_identity_conflict;
}

bool services_pending(const GraphServiceIdentity & services)
{
  return services.get_costmap_services == 0U || services.clear_services == 0U ||
    services.send_goal_services == 0U || !services.get_costmap_discovered ||
    !services.clear_discovered || !services.send_goal_discovered ||
    !services.get_costmap_owned || !services.clear_owned || !services.send_goal_owned;
}

bool services_conflict(const GraphServiceIdentity & services)
{
  return services.get_costmap_identity_conflict || services.clear_identity_conflict ||
    services.send_goal_identity_conflict || services.get_costmap_services > 1U ||
    services.clear_services > 1U || services.send_goal_services > 1U;
}
}  // namespace

GraphObservationStatus classify_graph_observation(
  const GraphObservation & observation, const GraphExpectation & expectation)
{
  if (services_conflict(observation.services)) {
    return GraphObservationStatus::GRAPH_SERVICE_IDENTITY_MISMATCH;
  }
  if (observation.publishers.empty()) {
    return GraphObservationStatus::GRAPH_NOT_YET_DISCOVERED;
  }
  if (observation.publishers.size() > 1U) {
    return GraphObservationStatus::GRAPH_DUPLICATE_SOURCE;
  }
  const auto & actual = observation.publishers.front();
  if (!endpoint_match(actual, expectation.publisher)) {
    return GraphObservationStatus::GRAPH_SOURCE_IDENTITY_MISMATCH;
  }
  const bool name_pending = actual.node_name == "_NODE_NAME_UNKNOWN_";
  const bool namespace_pending = actual.node_namespace == "_NODE_NAMESPACE_UNKNOWN_";
  if ((actual.node_name != expectation.publisher.node_name && !name_pending) ||
    (actual.node_namespace != expectation.publisher.node_namespace && !namespace_pending)) {
    return GraphObservationStatus::GRAPH_SOURCE_IDENTITY_MISMATCH;
  }
  if (services_pending(observation.services)) {
    if (name_pending || namespace_pending) {
      return GraphObservationStatus::GRAPH_SOURCE_METADATA_PENDING;
    }
    return GraphObservationStatus::GRAPH_SERVICE_NOT_YET_DISCOVERED;
  }
  if (!services_valid(observation.services)) {
    return GraphObservationStatus::GRAPH_SERVICE_IDENTITY_MISMATCH;
  }
  return name_pending || namespace_pending ?
    GraphObservationStatus::GRAPH_SOURCE_METADATA_PENDING : GraphObservationStatus::GRAPH_VALID;
}

bool graph_observation_is_fatal(GraphObservationStatus status)
{
  return status == GraphObservationStatus::GRAPH_DUPLICATE_SOURCE ||
    status == GraphObservationStatus::GRAPH_SOURCE_IDENTITY_MISMATCH ||
    status == GraphObservationStatus::GRAPH_SERVICE_IDENTITY_MISMATCH;
}

const char * graph_observation_status_text(GraphObservationStatus status)
{
  switch (status) {
    case GraphObservationStatus::GRAPH_NOT_YET_DISCOVERED: return "GRAPH_NOT_YET_DISCOVERED";
    case GraphObservationStatus::GRAPH_SOURCE_METADATA_PENDING: return "GRAPH_SOURCE_METADATA_PENDING";
    case GraphObservationStatus::GRAPH_VALID: return "GRAPH_VALID";
    case GraphObservationStatus::GRAPH_DUPLICATE_SOURCE: return "GRAPH_DUPLICATE_SOURCE";
    case GraphObservationStatus::GRAPH_SOURCE_IDENTITY_MISMATCH: return "GRAPH_SOURCE_IDENTITY_MISMATCH";
    case GraphObservationStatus::GRAPH_SERVICE_NOT_YET_DISCOVERED: return "GRAPH_SERVICE_NOT_YET_DISCOVERED";
    case GraphObservationStatus::GRAPH_SERVICE_IDENTITY_MISMATCH: return "GRAPH_SERVICE_IDENTITY_MISMATCH";
  }
  return "GRAPH_UNKNOWN";
}

bool graph_gate_allows_submission(
  const GraphObservation & observation, const GraphExpectation & expectation)
{
  return classify_graph_observation(observation, expectation) == GraphObservationStatus::GRAPH_VALID;
}

GraphConfirmationResult confirm_graph_observations(
  const std::vector<TimedGraphObservation> & observations,
  const GraphExpectation & expectation, const GraphConfirmationConfig & config)
{
  GraphConfirmationResult result;
  if (config.timeout <= std::chrono::milliseconds::zero() ||
    config.minimum_stable_observations == 0U || config.minimum_stable_separation < std::chrono::milliseconds::zero())
  {
    result.status = "GRAPH_DISCOVERY_TIMEOUT";
    result.final_reason = "invalid graph confirmation configuration";
    return result;
  }
  std::size_t stable = 0U;
  std::chrono::milliseconds first_valid{-1};
  std::chrono::milliseconds last_valid{-1};
  for (const auto & timed : observations) {
    if (timed.elapsed > config.timeout) {break;}
    ++result.observation_count;
    result.elapsed = timed.elapsed;
    const auto status = classify_graph_observation(timed.observation, expectation);
    result.last_observation_status = graph_observation_status_text(status);
    if (status == GraphObservationStatus::GRAPH_SOURCE_METADATA_PENDING) {
      ++result.metadata_pending_observation_count;
    }
    if (graph_observation_is_fatal(status)) {
      result.status = graph_observation_status_text(status);
      result.final_reason = status == GraphObservationStatus::GRAPH_DUPLICATE_SOURCE ?
        "duplicate map source" : status == GraphObservationStatus::GRAPH_SOURCE_IDENTITY_MISMATCH ?
        "map source identity mismatch" : "required service identity mismatch";
      return result;
    }
    if (status == GraphObservationStatus::GRAPH_VALID) {
      if (stable == 0U) {
        stable = 1U; first_valid = timed.elapsed; last_valid = timed.elapsed;
      } else if (timed.elapsed - last_valid >= config.minimum_stable_separation) {
        ++stable; last_valid = timed.elapsed;
      }
      if (stable >= config.minimum_stable_observations &&
        last_valid - first_valid >= config.minimum_stable_separation)
      {
        result.status = "GRAPH_CONFIRMED";
        result.final_reason = "stable unique publisher and service identities confirmed";
        return result;
      }
    } else {
      stable = 0U; first_valid = std::chrono::milliseconds{-1}; last_valid = first_valid;
      result.final_reason = status == GraphObservationStatus::GRAPH_NOT_YET_DISCOVERED ?
        "publisher not yet discovered" :
        status == GraphObservationStatus::GRAPH_DUPLICATE_SOURCE ?
        "duplicate map source" :
        status == GraphObservationStatus::GRAPH_SOURCE_IDENTITY_MISMATCH ?
        "map source identity mismatch" : status == GraphObservationStatus::GRAPH_SOURCE_METADATA_PENDING ?
        "publisher node metadata unresolved before deadline" : status ==
        GraphObservationStatus::GRAPH_SERVICE_NOT_YET_DISCOVERED ?
        "required service not yet discovered" : "required service identity mismatch";
    }
  }
  result.status = "GRAPH_DISCOVERY_TIMEOUT";
  if (result.final_reason.empty()) {result.final_reason = "graph confirmation deadline expired";}
  return result;
}

}  // namespace tag_ch2::ros_adapter
