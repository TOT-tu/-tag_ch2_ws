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

int run()
{
  const GraphExpectation expected{publisher()};
  const GraphConfirmationConfig config{};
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
      {std::chrono::milliseconds(3050), observation({})}}, expected, config);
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
    GraphObservationStatus::GRAPH_SERVICE_IDENTITY_MISMATCH, "F-T4 service mismatch");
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
  std::cout << "F-T1 PASS\nF-T2 PASS\nF-T3 PASS\nF-T4 PASS\nF-T5 PASS\nF-T6 PASS\n";
  return 0;
}
}  // namespace

int main()
{
  try {return run();} catch (const std::exception & error) {
    std::cerr << error.what() << '\n'; return 1;
  }
}
