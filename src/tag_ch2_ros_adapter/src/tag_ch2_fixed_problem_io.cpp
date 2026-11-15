#include "tag_ch2_ros_adapter/tag_ch2_fixed_problem_io.hpp"
#include <nlohmann/json.hpp>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>
#include <cmath>
#include <spawn.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

extern char ** environ;
namespace tag_ch2::ros_adapter
{
namespace
{
using Json = nlohmann::json;
void check(bool valid, const std::string & why)
{if (!valid) {throw std::runtime_error(why);}}
Json id_json(const FrozenSourceIdentity & id)
{
  Json j;
#define C1_ID(field) j[#field] = std::to_string(id.field)
  C1_ID(run_id); C1_ID(decision_id); C1_ID(freeze_id); C1_ID(joint_snapshot_id);
  C1_ID(candidate_pool_snapshot_id); C1_ID(map_snapshot_id); C1_ID(map_epoch);
  C1_ID(occupancy_content_version); C1_ID(cost_content_version); C1_ID(candidate_batch_id);
  C1_ID(explorer_parameter_fingerprint); C1_ID(local_parameter_version);
#undef C1_ID
  j["candidate_session_id"] = id.candidate_session_id;
  j["source_revision"] = id.source_revision;
  j["planner"] = {{"action_name",id.planner.action_name},{"planner_id",id.planner.planner_id},
    {"use_start",id.planner.use_start},{"configuration_identity",id.planner.configuration_identity},
    {"configuration_source",id.planner.configuration_source},
    {"configuration_version",std::to_string(id.planner.configuration_version)}};
  return j;
}
template<typename T> Json optional_id(const std::optional<T> & value)
{return value ? Json(std::to_string(*value)) : Json(nullptr);}
Json versions(const CandidateSourceVersionMetadata & v)
{
  return {{"candidate_set_version", optional_id(v.candidate_set_version)},
    {"map_generation", optional_id(v.map_generation)},
    {"decision_map_generation", optional_id(v.decision_map_generation)},
    {"costmap_generation", optional_id(v.costmap_generation)},
    {"local_costmap_generation", optional_id(v.local_costmap_generation)},
    {"source_timestamp_ns", optional_id(v.source_timestamp_ns)}};
}
void write_json(const std::filesystem::path & path, const Json & j)
{
  // nlohmann serializes nonfinite floats as null; reject them explicitly first.
  const std::function<void(const Json &)> finite = [&](const Json & value) {
      if (value.is_number_float()) {check(std::isfinite(value.get<double>()), "nonfinite export value");}
      else if (value.is_structured()) {for (const auto & child : value) {finite(child);}}
    };
  finite(j);
  std::ofstream out(path); out.exceptions(std::ios::badbit | std::ios::failbit);
  out << j.dump(2) << '\n'; out.close();
}
template<typename Record>
Json map_json(const Record & r, const std::filesystem::path & path, const char * encoding)
{
  const auto & g = r.grid->geometry(); const auto & m = r.metadata;
  std::ofstream out(path, std::ios::binary);out.exceptions(std::ios::badbit | std::ios::failbit);
  for (std::size_t i = 0; i < r.grid->cell_count(); ++i) {
    // Copy the original one-byte representation, including int8(-1)/uint8(255).
    const auto value = r.grid->value(i); out.write(reinterpret_cast<const char *>(&value), 1);
  }
  out.close();
  return {{"geometry", {{"width",g.width},{"height",g.height},{"resolution",g.resolution},
      {"origin_x",g.origin.x},{"origin_y",g.origin.y},{"origin_yaw",g.yaw},{"origin_z",m.origin_z}}},
    {"frame_id",m.frame_id},{"quaternion_xyzw",m.quaternion_xyzw},
    {"header_stamp_ns",std::to_string(m.stamp_ns)},
    {"map_load_time_ns",std::to_string(m.map_load_time_ns)},
    {"update_time_ns",std::to_string(m.update_time_ns)},
    {"receive_version",std::to_string(r.receive_version)},
    {"content_version",std::to_string(r.content_version)},{"epoch",std::to_string(r.epoch)},
    {"received_sim_time_ns",std::to_string(r.received_sim_time_ns)},
    {"received_steady_time_ns",std::to_string(std::chrono::duration_cast<std::chrono::nanoseconds>(r.received_steady_time.time_since_epoch()).count())},
    {"encoding",encoding}};
}

Json publish(const std::filesystem::path & script, const std::filesystem::path & stage)
{
  int channel[2];check(pipe(channel) == 0, "publisher pipe failed");
  posix_spawn_file_actions_t actions;posix_spawn_file_actions_init(&actions);
  posix_spawn_file_actions_adddup2(&actions, channel[1], STDOUT_FILENO);
  posix_spawn_file_actions_addclose(&actions, channel[0]);
  posix_spawn_file_actions_addclose(&actions, channel[1]);
  std::string name = script.string(), path = stage.string();
  char * argv[] = {const_cast<char *>("python3"), name.data(), path.data(),
    const_cast<char *>("--publish"), nullptr};
  pid_t pid{};const int rc = posix_spawnp(&pid, "python3", &actions, nullptr, argv, environ);
  posix_spawn_file_actions_destroy(&actions);close(channel[1]);
  if (rc != 0) {close(channel[0]);throw std::runtime_error("cannot spawn C1 validator");}
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(60);
  std::string output;int status{};bool done = false;
  while (std::chrono::steady_clock::now() < deadline) {
    pollfd descriptor{channel[0], POLLIN, 0};poll(&descriptor, 1, 100);
    if (descriptor.revents & POLLIN) {
      char buffer[4096];const auto n = read(channel[0], buffer, sizeof(buffer));
      if (n > 0) {output.append(buffer, static_cast<std::size_t>(n));}
    }
    if (output.size() > 65536) {break;}
    if (waitpid(pid, &status, WNOHANG) == pid) {done = true;break;}
  }
  if (!done) {kill(pid, SIGKILL);waitpid(pid, &status, 0);}
  // The child has exited; drain the remaining bounded response.
  char buffer[4096];ssize_t count{};
  while ((count = read(channel[0], buffer, sizeof(buffer))) > 0) {output.append(buffer, count);}
  close(channel[0]);
  check(done && WIFEXITED(status) && WEXITSTATUS(status) == 0,
    "C1 validation/publication failed: " + output);
  return Json::parse(output);
}
}  // namespace

FixedProblemExportResult export_fixed_problem(
  const RosFrozenDecisionBundle & bundle, const FrozenQueryConfiguration & config,
  const RosCurrencyBridgeResult & currency, const std::filesystem::path & root,
  const std::filesystem::path & script, const std::function<void()> & before_publish)
{
  std::filesystem::path stage;
  try {
    check(bundle.joint_snapshot && currency.current && currency.full.status == FullCurrencyStatus::CURRENT &&
      !currency.decision.hard_invalid(), "missing snapshot or non-CURRENT freeze");
    const auto rebuilt = build_ros_frozen_decision_bundle({bundle.joint_snapshot,
      bundle.source_identity.run_id,bundle.source_identity.decision_id,
      bundle.source_identity.freeze_id,bundle.configured_horizon,
      bundle.planner_configuration,bundle.frozen_at});
    check(rebuilt.bundle && same_frozen_source_identity(rebuilt.bundle->source_identity,bundle.source_identity) &&
      rebuilt.bundle->effective_horizon == bundle.effective_horizon &&
      rebuilt.bundle->candidate_count == bundle.candidate_count, "bundle/joint identity mismatch");
    const auto canonical = make_frozen_query_configuration(config.values);
    const auto & joint = *bundle.joint_snapshot;const auto & pool = *joint.candidate_pool();
    check(canonical.canonical == config.canonical && canonical.local_parameter_version == config.local_parameter_version &&
      config.local_parameter_version == joint.local_parameter_version() &&
      config.canonical == bundle.planner_configuration.relevant_configuration_identity,
      "configuration does not match retained freeze");
    const auto & u = joint.unified_cost();const auto & r = joint.risk_configuration();
    check(u.distance_weight == config.values.distance_weight && u.sensor_range == config.values.sensor_range_m &&
      u.gain_exponent == config.values.gain_exponent && u.endpoint_policy == EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED &&
      u.start_tolerance == config.values.start_tolerance_m && u.goal_tolerance == config.values.goal_tolerance_m &&
      u.epsilon == config.values.cost_epsilon && r.corridor_half_width == config.values.corridor_half_width_m &&
      r.occupied_threshold == config.values.occupied_threshold &&
      r.weights.occupied == config.values.risk_weight_occupied && r.weights.unknown == config.values.risk_weight_unknown &&
      r.weights.navigation_cost == config.values.risk_weight_navigation_cost && pool.max_candidates() == config.values.max_candidates &&
      joint.maximum_candidate_map_time_delta_ns() <= config.values.max_candidate_map_time_delta_ns,
      "actual frozen cost/risk configuration mismatch");
    check(joint.map_association().status == SourceAssociationStatus::NOT_VERIFIED &&
      !bundle.strict_map_association_verified, "C1 only exports explicitly unverified source-map association");
    check(joint.batch()->source_trust == FormalCandidateSourceTrustStatus::VERIFIED_MAIN_EXPLORER,
      "formal source trust required");
    std::filesystem::create_directories(root);
    std::string pattern = (std::filesystem::absolute(root) / ".staging_XXXXXX").string();
    check(mkdtemp(pattern.data()) != nullptr, "cannot create C1 staging directory");stage = pattern;
    const Json identity = id_json(bundle.source_identity);const auto & maps = *joint.maps();
    Json map = {{"source_identity",identity},{"map_snapshot_id",std::to_string(maps.snapshot_id)},
      {"map_epoch",std::to_string(maps.epoch)},
      {"snapshot_simulation_time_ns",std::to_string(maps.simulation_time_ns)},
      {"timestamp_delta_ns",std::to_string(maps.timestamp_delta_ns)},
      {"maximum_candidate_map_time_delta_ns",std::to_string(joint.maximum_candidate_map_time_delta_ns())},
      {"occupancy",map_json(*maps.occupancy,stage/"occupancy_grid.bin","int8-row-major")},
      {"cost",map_json(*maps.cost,stage/"raw_costmap.bin","uint8-row-major")}};
    write_json(stage/"map_identity.json",map);
    const auto & batch = pool.batch_metadata();const auto & robot = pool.robot_pose();
    Json candidates = {{"source_identity",identity},
      {"candidate_pool_snapshot_id",std::to_string(pool.snapshot_id())},
      {"candidate_session_id",batch.session_id},{"candidate_batch_id",std::to_string(batch.batch_id)},
      {"candidate_source_revision",batch.source_revision},{"candidate_source_kind",batch.source_kind_label},
      {"parameter_fingerprint",std::to_string(batch.parameter_fingerprint)},
      {"source_version_metadata",versions(batch.source_version)},
      {"processing_mode",batch.processing_mode == CandidateProcessingMode::NORMAL ? "NORMAL" : "ESCAPE"},
      {"suppression_status",batch.suppression_status == SuppressionFilterStatus::CONFIRMED_FILTERED ? "CONFIRMED_FILTERED" : "NOT_VERIFIED"},
      {"candidates_before_suppression",joint.batch()->candidates_before_suppression},
      {"candidates_after_suppression",joint.batch()->candidates_after_suppression},
      {"normalized_count",pool.normalized_candidates().size()},
      {"rejected_count",pool.rejected_candidates().size()},
      {"candidate_count",bundle.candidate_count},
      {"robot_pose",{{"robot_x",robot.position.x},{"robot_y",robot.position.y},{"robot_yaw",robot.yaw},
        {"frame_id",robot.frame_id},{"pose_timestamp_ns",std::to_string(robot.timestamp_ns)},
        {"pose_source",robot.pose_source},{"pose_version",optional_id(robot.pose_version)}}},
      {"candidates",Json::array()}};
    for (const auto & entry : pool.candidates()) {
      const auto & c = entry.candidate;const auto & s = c.source;
      candidates["candidates"].push_back({{"candidate_id",entry.candidate_id},
        {"source_index",s.source_index},{"pre_suppression_source_index",s.pre_suppression_source_index ? Json(*s.pre_suppression_source_index) : Json(nullptr)},
        {"source_id",s.source_id ? Json(*s.source_id) : Json(nullptr)},
        {"representative_position_x",c.representative_position.x},{"representative_position_y",c.representative_position.y},
        {"position_source",c.position_source == RepresentativePositionSource::GOAL_POINT ? "GOAL_POINT" : "CENTER_FALLBACK"},
        {"centroid_x",s.centroid.x},{"centroid_y",s.centroid.y},{"center_x",s.center_point.x},{"center_y",s.center_point.y},
        {"goal_x",s.goal_point ? Json(s.goal_point->x) : Json(nullptr)},
        {"goal_y",s.goal_point ? Json(s.goal_point->y) : Json(nullptr)},
        {"frontier_size",s.frontier_size},{"source_frame_id",s.source_frame_id},
        {"sorted_position",c.sorted_position},{"pre_sort_position",c.pre_sort_position},
        {"goal_validation",to_string(c.goal_validation)},{"center_validation",to_string(c.center_validation)},
        {"source_version_metadata",versions(s.source_version)},
        {"navigation_status","POSITION_VALID_PATH_NOT_VERIFIED"}});
    }
    write_json(stage/"candidate_pool.json",candidates);
    const auto & v = config.values;Json values;
#define C1_CONFIG(field) values[#field] = v.field
    C1_CONFIG(distance_weight); C1_CONFIG(sensor_range_m); C1_CONFIG(gain_exponent);
    C1_CONFIG(endpoint_policy); C1_CONFIG(start_tolerance_m); C1_CONFIG(goal_tolerance_m);
    C1_CONFIG(cost_epsilon); C1_CONFIG(corridor_half_width_m); C1_CONFIG(occupied_threshold);
    C1_CONFIG(risk_weight_occupied); C1_CONFIG(risk_weight_unknown); C1_CONFIG(risk_weight_navigation_cost);
    C1_CONFIG(max_candidates);
#undef C1_CONFIG
    values["max_candidate_map_time_delta_ns"] = std::to_string(v.max_candidate_map_time_delta_ns);
    const Json query_config = {{"source_identity",identity},{"values",values},
      {"canonical",config.canonical},{"local_parameter_version",std::to_string(config.local_parameter_version)},
      {"configured_horizon",bundle.configured_horizon},{"effective_horizon",bundle.effective_horizon}};
    write_json(stage/"query_configuration.json",query_config);
    const auto & planner = bundle.planner_configuration;
    const Json planner_config = {{"source_identity",identity},
      {"planner_action_name",planner.action_name},{"planner_id",planner.planner_id},{"planner_use_start",planner.use_start},
      {"planner_configuration_source",planner.configuration_source},
      {"planner_configuration_version",std::to_string(planner.configuration_version)},
      {"relevant_configuration_identity",planner.relevant_configuration_identity},
      {"planner_runtime_configuration_status","NOT_VERIFIED"}};
    write_json(stage/"planner_configuration.json",planner_config);
    std::ostringstream csv;csv.exceptions(std::ios::badbit | std::ios::failbit);
    csv.imbue(std::locale::classic());csv << std::setprecision(17);
    csv << "source_node_id,target_node_id,source_x,source_y,target_x,target_y,candidate_pool_snapshot_id,target_information_gain,heuristic_cost,parameter_version,requested_start_x,requested_start_y,requested_start_yaw,requested_goal_x,requested_goal_y,requested_goal_yaw,frame_id,planner_id,planner_use_start\n";
    const auto quoted = [](const std::string & s) {
        std::string value = "\"";for (char c : s) {if (c == '"') {value += '"';}value += c;}return value + '"';};
    for (const auto & relation : pool.relations()) {
      const auto query = build_frozen_planner_query(bundle,bundle.source_identity,
        {relation.source_node_id,relation.target_node_id});
      check(query.request.has_value(),"cannot build frozen query contract: " + query.reason);
      const auto & q = *query.request;
      csv << relation.source_node_id << ',' << relation.target_node_id << ','
        << relation.source_position.x << ',' << relation.source_position.y << ','
        << relation.target_position.x << ',' << relation.target_position.y << ','
        << relation.candidate_pool_snapshot_id << ',' << q.target_information_gain << ','
        << q.heuristic_cost << ',' << relation.parameter_version << ','
        << q.start.position.x << ',' << q.start.position.y << ',' << q.start.yaw << ','
        << q.goal.position.x << ',' << q.goal.position.y << ',' << q.goal.yaw << ','
        << quoted(q.start.frame_id) << ',' << quoted(q.planner_id) << ',' << (q.use_start ? "true" : "false") << '\n';
    }
    {std::ofstream out(stage/"directed_relations.csv");out.exceptions(std::ios::badbit | std::ios::failbit);out << csv.str();out.close();}
    write_json(stage/"problem_manifest.json",{{"schema_version",1},{"source_identity",identity},
      {"candidate_count",bundle.candidate_count},{"effective_horizon",bundle.effective_horizon},
      {"source_map_association_status",to_string(joint.map_association().status)},
      {"joint_build_status","VALID_MAP_ASSOCIATION_NOT_VERIFIED"},
      {"freeze_currency_status","CURRENT"},{"export_status","STAGING"},
      {"controlled_planner_map_consistency","NOT_TESTED"},{"reference_cost_matrix","NOT_GENERATED"}});
    const auto verify_frozen_roundtrip = [&](const std::filesystem::path & directory) {
        const auto json_matches = [&](const char * name,const Json & expected) {
            std::ifstream in(directory/name);check(in.good(),"roundtrip file missing");
            const auto loaded = Json::parse(in);check(loaded == expected,std::string("frozen JSON roundtrip mismatch: ") + name);
          };
        json_matches("map_identity.json",map);json_matches("candidate_pool.json",candidates);
        json_matches("query_configuration.json",query_config);json_matches("planner_configuration.json",planner_config);
        const auto grid_matches = [&](const char * name,const auto & grid) {
            std::ifstream in(directory/name,std::ios::binary);check(in.good(),"roundtrip binary missing");
            for (std::size_t i = 0; i < grid.cell_count(); ++i) {
              char actual{};in.read(&actual,1);const auto expected = grid.value(i);
              check(in.good() && static_cast<unsigned char>(actual) == static_cast<unsigned char>(expected),
                std::string("frozen grid roundtrip mismatch: ") + name);
            }
            check(in.peek() == std::char_traits<char>::eof(),"extra grid bytes");
          };
        grid_matches("occupancy_grid.bin",*maps.occupancy->grid);
        grid_matches("raw_costmap.bin",*maps.cost->grid);
        std::ifstream in(directory/"directed_relations.csv",std::ios::binary);
        const std::string loaded((std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>());
        check(loaded == csv.str(),"frozen query contracts roundtrip mismatch");
      };
    // Verify against the retained original object before permitting publication,
    // and again after the independent Python loader/atomic rename completes.
    verify_frozen_roundtrip(stage);
    if (before_publish) {before_publish();}
    const auto result = publish(script,stage);
    verify_frozen_roundtrip(result.at("directory").get<std::string>());
    return {true,result.at("newly_published").get<bool>(),result.at("problem_id").get<std::string>(),
      result.at("directory").get<std::string>(),"validated fixed problem",true};
  } catch (const std::exception & error) {
    std::error_code ignored;
    if (!stage.empty()) {std::filesystem::remove_all(stage,ignored);}
    return {false,false,"",{},error.what()};
  }
}
}  // namespace tag_ch2::ros_adapter
