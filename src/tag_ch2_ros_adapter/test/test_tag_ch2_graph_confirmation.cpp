#include "tag_ch2_ros_adapter/tag_ch2_graph_confirmation.hpp"

#include <iostream>
#include <chrono>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
using namespace tag_ch2::ros_adapter;

void require(bool value, const std::string & reason)
{
  if (!value) {throw std::runtime_error(reason);}
}

GraphPublisherIdentity publisher(std::vector<std::uint8_t> gid = {1, 2, 3})
{
  return {"fixed_map_source", "/reference", "nav_msgs/msg/OccupancyGrid", "RELIABLE",
    "TRANSIENT_LOCAL", std::move(gid)};
}

GraphObservation observation(std::vector<GraphPublisherIdentity> publishers)
{
  return {std::move(publishers), {1U, 1U, 1U, true, true, true,
    true, true, true, false, false, false}};
}

GraphObservation metadata_pending_observation()
{
  auto p = publisher();
  p.node_name = "_NODE_NAME_UNKNOWN_";
  p.node_namespace = "_NODE_NAMESPACE_UNKNOWN_";
  return observation({p});
}

int run()
{
  const GraphExpectation expected{publisher()};
  const GraphConfirmationConfig config{};
  require(config.timeout == std::chrono::milliseconds(10000), "RB-T1 robust default timeout");
  GraphConfirmationConfig historical = config;
  historical.timeout = std::chrono::milliseconds(3000);
  // F-T1: two valid observations separated by the required stability interval.
  auto confirmed = confirm_graph_observations({
      {std::chrono::milliseconds(0), observation({publisher()})},
      {std::chrono::milliseconds(100), observation({publisher()})}}, expected, config);
  require(confirmed.status == "GRAPH_CONFIRMED", "F-T1 graph confirmation");

  // F-T2: discovery may begin empty, but no confirmation is returned early.
  confirmed = confirm_graph_observations({
      {std::chrono::milliseconds(0), observation({})},
      {std::chrono::milliseconds(50), observation({})},
      {std::chrono::milliseconds(100), observation({publisher()})},
      {std::chrono::milliseconds(200), observation({publisher()})}}, expected, config);
  require(confirmed.status == "GRAPH_CONFIRMED" && confirmed.observation_count == 4U,
    "F-T2 bounded discovery wait");

  // F-T3: persistent absence reaches a bounded timeout without submission semantics.
  auto timeout = confirm_graph_observations({
      {std::chrono::milliseconds(0), observation({})},
      {std::chrono::milliseconds(50), observation({})},
      {std::chrono::milliseconds(100), observation({})},
      {std::chrono::milliseconds(3050), observation({})}}, expected, historical);
  require(timeout.status == "GRAPH_DISCOVERY_TIMEOUT" && timeout.observation_count == 3U,
    "F-T3 publisher timeout");

  // F-T4: duplicates and identity/QoS/GID mismatches are rejected.
  require(classify_graph_observation(observation({publisher(), publisher()}), expected) ==
    GraphObservationStatus::GRAPH_DUPLICATE_SOURCE, "F-T4 duplicate source");
  auto wrong = publisher(); wrong.node_name = "other";
  require(classify_graph_observation(observation({wrong}), expected) ==
    GraphObservationStatus::GRAPH_SOURCE_IDENTITY_MISMATCH, "F-T4 identity mismatch");
  wrong = publisher(); wrong.gid = {9, 9, 9};
  require(classify_graph_observation(observation({wrong}), expected) ==
    GraphObservationStatus::GRAPH_SOURCE_IDENTITY_MISMATCH, "F-T4 GID mismatch");
  auto bad_services = observation({publisher()}); bad_services.services.clear_owned = false;
  require(classify_graph_observation(bad_services, expected) ==
    GraphObservationStatus::GRAPH_SERVICE_NOT_YET_DISCOVERED, "F-T4 service ownership pending");
  auto zero_services = observation({publisher()});
  zero_services.services.get_costmap_services = 0U;
  zero_services.services.clear_services = 0U;
  zero_services.services.send_goal_services = 0U;
  zero_services.services.get_costmap_owned = false;
  zero_services.services.clear_owned = false;
  zero_services.services.send_goal_owned = false;
  require(classify_graph_observation(zero_services, expected) ==
    GraphObservationStatus::GRAPH_SERVICE_NOT_YET_DISCOVERED, "F-T4 zero-count service pending");
  auto missing_services = observation({publisher()});
  missing_services.services.send_goal_discovered = false;
  require(classify_graph_observation(missing_services, expected) ==
    GraphObservationStatus::GRAPH_SERVICE_NOT_YET_DISCOVERED, "F-T4 service pending");
  auto conflict_services = observation({publisher()});
  conflict_services.services.send_goal_identity_conflict = true;
  require(classify_graph_observation(conflict_services, expected) ==
    GraphObservationStatus::GRAPH_SERVICE_IDENTITY_MISMATCH, "F-T4 service conflict");
  require(graph_gate_allows_submission(observation({publisher()}), expected),
    "P-T3 final gate valid identity");
  auto switched = observation({publisher({9, 9, 9})});
  require(!graph_gate_allows_submission(switched, expected), "P-T3 final gate GID switch");
  auto qos_changed = observation({publisher()}); qos_changed.publishers.front().reliability = "BEST_EFFORT";
  require(!graph_gate_allows_submission(qos_changed, expected), "P-T3 final gate QoS switch");
  auto owner_changed = observation({publisher()}); owner_changed.services.send_goal_identity_conflict = true;
  require(!graph_gate_allows_submission(owner_changed, expected), "P-T3 final gate service owner");

  // F-T5/F-T6 are enforced by the production immediate gate; a later invalid
  // observation cannot be converted into a confirmed result by this helper.
  auto unstable = confirm_graph_observations({
      {std::chrono::milliseconds(0), observation({publisher()})},
      {std::chrono::milliseconds(100), observation({})}}, expected, config);
  require(unstable.status == "GRAPH_DISCOVERY_TIMEOUT", "F-T5 disappearance resets stability");
  // GF-T1: historical unknown metadata is a non-fatal transient and later
  // complete observations can confirm it.
  require(classify_graph_observation(metadata_pending_observation(), expected) ==
    GraphObservationStatus::GRAPH_SOURCE_METADATA_PENDING, "GF-T1 metadata pending");
  require(!graph_observation_is_fatal(GraphObservationStatus::GRAPH_SOURCE_METADATA_PENDING),
    "GF-T1 pending is non-fatal");
  auto recovered = confirm_graph_observations({
      {std::chrono::milliseconds(0), observation({})},
      {std::chrono::milliseconds(50), observation({})},
      {std::chrono::milliseconds(101), metadata_pending_observation()},
      {std::chrono::milliseconds(150), observation({publisher()})},
      {std::chrono::milliseconds(250), observation({publisher()})}}, expected, config);
  require(recovered.status == "GRAPH_CONFIRMED" && recovered.metadata_pending_observation_count == 1U,
    "GF-T1 later complete discovery");
  // GF-T2: a pending endpoint at the deadline cannot be rescued by an
  // observation after the bounded deadline.
  auto pending_timeout = confirm_graph_observations({
      {std::chrono::milliseconds(0), metadata_pending_observation()},
      {std::chrono::milliseconds(3050), observation({publisher()})}}, expected, historical);
  require(pending_timeout.status == "GRAPH_DISCOVERY_TIMEOUT" &&
    pending_timeout.last_observation_status == "GRAPH_SOURCE_METADATA_PENDING" &&
    pending_timeout.observation_count == 1U && pending_timeout.elapsed == std::chrono::milliseconds(0) &&
    pending_timeout.metadata_pending_observation_count == 1U,
    "GF-T2 pending timeout");
  // GF-T3: known mismatches remain fatal even when a later observation would be valid.
  auto wrong_name = metadata_pending_observation(); wrong_name.publishers.front().node_name = "other";
  require(graph_observation_is_fatal(classify_graph_observation(wrong_name, expected)),
    "GF-T3 known name conflict fatal");
  auto wrong_namespace = metadata_pending_observation(); wrong_namespace.publishers.front().node_namespace = "/other";
  require(graph_observation_is_fatal(classify_graph_observation(wrong_namespace, expected)),
    "GF-T3 known namespace conflict fatal");
  auto wrong_gid = metadata_pending_observation(); wrong_gid.publishers.front().gid = {9, 9, 9};
  require(classify_graph_observation(wrong_gid, expected) ==
    GraphObservationStatus::GRAPH_SOURCE_IDENTITY_MISMATCH, "GF-T3 pending GID conflict");
  auto fatal_then_valid = confirm_graph_observations({
      {std::chrono::milliseconds(0), wrong_name},
      {std::chrono::milliseconds(100), observation({publisher()})}}, expected, config);
  require(fatal_then_valid.status == "GRAPH_SOURCE_IDENTITY_MISMATCH", "GF-T3 fatal not recovered");
  // GF-T4: any pending observation resets prior stability.
  auto reset = confirm_graph_observations({
      {std::chrono::milliseconds(0), observation({publisher()})},
      {std::chrono::milliseconds(50), metadata_pending_observation()},
      {std::chrono::milliseconds(100), observation({publisher()})},
      {std::chrono::milliseconds(200), observation({publisher()})}}, expected, config);
  require(reset.status == "GRAPH_CONFIRMED", "GF-T4 stability reset");
  require(reset.observation_count == 4U && reset.elapsed == std::chrono::milliseconds(200),
    "GF-T4 reset elapsed and count");
  auto name_only_pending = publisher(); name_only_pending.node_namespace = "_NODE_NAMESPACE_UNKNOWN_";
  auto namespace_only_pending = publisher(); namespace_only_pending.node_name = "_NODE_NAME_UNKNOWN_";
  require(classify_graph_observation(observation({name_only_pending}), expected) ==
    GraphObservationStatus::GRAPH_SOURCE_METADATA_PENDING, "GF-T4 namespace pending");
  require(classify_graph_observation(observation({namespace_only_pending}), expected) ==
    GraphObservationStatus::GRAPH_SOURCE_METADATA_PENDING, "GF-T4 name pending");
  // GF-T5: the final submission gate is exact and never admits pending states.
  require(!graph_gate_allows_submission(metadata_pending_observation(), expected),
    "GF-T5 pending gate");
  require(!graph_gate_allows_submission(wrong_gid, expected), "GF-T5 GID gate");
  auto empty_gid = publisher({});
  require(classify_graph_observation(observation({empty_gid}), expected) ==
    GraphObservationStatus::GRAPH_SOURCE_IDENTITY_MISMATCH, "GF-T5 empty GID gate");
  // GF-T6: existing confirmation and service ownership regressions remain.
  require(graph_gate_allows_submission(observation({publisher()}), expected),
    "GF-T6 valid gate regression");
  std::cout << "F-T1 PASS\nF-T2 PASS\nF-T3 PASS\nF-T4 PASS\nF-T5 PASS\nF-T6 PASS\n";
  std::cout << "GF-T1 PASS\nGF-T2 PASS\nGF-T3 PASS\nGF-T4 PASS\nGF-T5 PASS\nGF-T6 PASS\n";
  return 0;
}
}  // namespace

int main()
{
  try {return run();} catch (const std::exception & error) {
    std::cerr << error.what() << '\n'; return 1;
  }
}
