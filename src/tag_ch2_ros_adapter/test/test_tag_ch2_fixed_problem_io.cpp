#include "tag_ch2_ros_adapter/tag_ch2_fixed_problem_io.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <set>
#include <sys/wait.h>
#include <unistd.h>
using namespace tag_ch2;
using namespace tag_ch2::ros_adapter;
using Json = nlohmann::json;
namespace fs = std::filesystem;
namespace
{
constexpr char revision[] = "37db975e0ec26cba504a194b0d5dad2a22d6d012";
void require(bool v,const std::string & message) {if (!v) {throw std::runtime_error(message);}}
Json read(const fs::path & path) {std::ifstream in(path);Json j;in >> j;return j;}
struct Fixture
{
  MapSnapshotStore maps;
  FrontierBatchStore batches{FrontierBatchAdapterConfig{2U,1U,"MAIN_FRONTIER_EXPLORER_POST_SUPPRESSION",{revision}}};
  FrozenQueryConfiguration config;
  std::optional<RosFrozenDecisionBundle> bundle;
  RosCurrencyBridgeResult currency;
  Fixture(int variant=0,std::size_t count=3,bool invalid_revision=false)
  {
    QueryConfigurationValues v;v.max_candidates=3;
    if (variant==6) {v.distance_weight=2.;}
    config=make_frozen_query_configuration(v);
    nav_msgs::msg::OccupancyGrid occ;
    occ.header.frame_id="map";occ.header.stamp.sec=10;
    occ.info.width=30;occ.info.height=30;occ.info.resolution=1.;occ.info.origin.orientation.w=1.;
    occ.data.assign(900,0);occ.data[0]=variant==1?0:-1;
    nav2_msgs::msg::Costmap cost;cost.header=occ.header;
    cost.metadata.size_x=60;cost.metadata.size_y=60;cost.metadata.resolution=.5;
    cost.metadata.origin.orientation.w=1.;cost.data.assign(3600,10);cost.data[0]=variant==2?0:255;
    maps.receive_occupancy(occ,10000000000LL);maps.receive_cost(cost,10000000000LL);
    auto captured=maps.capture(10000000000LL);require(captured.snapshot!=nullptr,"capture");
    frontier_exploration_ros2::msg::TagCh2FrontierBatch batch;
    batch.header=occ.header;batch.schema_version=2;batch.source_revision=invalid_revision?"wrong":revision;
    batch.source_kind="MAIN_FRONTIER_EXPLORER_POST_SUPPRESSION";batch.session_id="C1-test";batch.batch_id=9007199254741001ULL;
    batch.event_type=batch.EVENT_NORMAL_SELECTION;
    batch.outcome=count?batch.OUTCOME_CANDIDATES_AVAILABLE:batch.OUTCOME_NO_CANDIDATES;
    batch.suppression_filter_executed=true;batch.suppression_enabled=true;batch.suppression_runtime_active=true;
    batch.candidates_before_suppression=count;batch.candidates_after_suppression=count;
    batch.map_generation=1;batch.decision_map_generation=2;batch.costmap_generation=3;batch.local_costmap_generation=4;
    batch.robot_pose.position.x=variant==5?3.:2.5;batch.robot_pose.position.y=2.5;
    batch.robot_pose.orientation.w=1.;batch.robot_pose_stamp.sec=10;batch.robot_pose_source="deterministic-fixture";
    batch.parameters.schema_version=1;batch.parameters.global_frame="map";batch.parameters.robot_base_frame="base_footprint";
    batch.parameters.fingerprint_fnv1a64=formal_candidate_parameter_fingerprint(batch.parameters);
    const double xs[]={9.5,5.5,7.5};
    for (std::size_t i=0;i<count;++i) {
      frontier_exploration_ros2::msg::TagCh2FrontierCandidate c;
      c.source_index=i;c.pre_suppression_source_index=i;c.centroid.x=xs[i];c.centroid.y=5.5;
      c.center_point=c.centroid;c.has_goal_point=true;c.goal_point=c.centroid;
      if (variant==7 && i==1) {c.has_goal_point=false;}
      if (variant==3 && i==1) {c.goal_point.x+=.2;}
      c.size=static_cast<std::int32_t>(5+i+(variant==4?2:0));batch.candidates.push_back(c);
    }
    const auto adapted=batches.receive(batch);
    if (invalid_revision) {require(!adapted.batch,"invalid revision accepted");return;}
    require(adapted.batch!=nullptr,"batch");
    JointSnapshotBuildRequest request;
    request.joint_snapshot_id=81;request.candidate_pool_snapshot_id=82;
    request.maps=captured.snapshot;request.batch=adapted.batch;request.required_source_revision=revision;
    request.max_candidates=3;request.unified_cost=config.unified_cost;
    request.local_parameter_version=config.local_parameter_version;request.risk_configuration=config.risk_configuration;
    request.map_evidence.claimed_status=SourceAssociationStatus::NOT_VERIFIED;
    FastCorridorWorkspace ws;const auto joint=build_joint_decision_snapshot(request,ws);
    require(joint.snapshot!=nullptr,"joint");
    const PlannerConfigurationIdentity planner{"/compute_path_to_pose","GridBased",true,config.canonical,"test-declaration",1};
    auto frozen=build_ros_frozen_decision_bundle({joint.snapshot,9007199254741003ULL,2,3,2,planner,std::chrono::steady_clock::now()});
    if (!count) {require(!frozen.bundle,"empty bundle accepted");return;}
    require(frozen.bundle.has_value(),"freeze");bundle=*frozen.bundle;
    currency=observe_ros_decision_currency(*bundle,maps,batches,config.local_parameter_version,planner);
    require(currency.current,"currency");
  }
};
}
int main()
{
  try {
    std::string pattern=(fs::current_path()/"c1_fixture_XXXXXX").string();
    require(mkdtemp(pattern.data())!=nullptr,"test temp");const fs::path root=pattern;
    Fixture fixture;const auto & b=*fixture.bundle;
    auto run=[&](Fixture & f,const fs::path & directory) {
        return export_fixed_problem(*f.bundle,f.config,f.currency,directory,C1_VALIDATOR_SCRIPT);
      };
    const auto result=run(fixture,root/"normal");require(result.success,result.reason);
    require(result.frozen_roundtrip_verified,"T1 original frozen object readback not verified");
    auto manifest=read(result.directory/"problem_manifest.json");
    require(manifest["source_identity"]["run_id"]=="9007199254741003","lossless ID");
    require(fs::file_size(result.directory/"occupancy_grid.bin")==900 && fs::file_size(result.directory/"raw_costmap.bin")==3600,"T1 dimensions");
    const auto pool=read(result.directory/"candidate_pool.json");
    require(pool["candidates"][0]["source_index"]==1 && pool["candidates"][0]["candidate_id"]==1,"T2 source index confused with node ID");
    require(pool["candidates"][1]["source_index"]==2 && pool["candidates"][2]["source_index"]==0,"T2 order");
    for (const auto & relation:b.joint_snapshot->candidate_pool()->relations()) {
      const auto q=build_frozen_planner_query(b,b.source_identity,{relation.source_node_id,relation.target_node_id});
      require(q.request.has_value(),"T4 production query contract");
    }
    const auto again=run(fixture,root/"normal");
    require(again.success && !again.newly_published && again.problem_id==result.problem_id,"T5 repeat identity/idempotent publication");
    std::set<std::string> identities{result.problem_id};
    for (int variant=1;variant<=6;++variant) {
      Fixture altered(variant);const auto r=run(altered,root/("variant_"+std::to_string(variant)));
      require(r.success,r.reason);require(identities.insert(r.problem_id).second,"T6 content identity collision");
    }
    Fixture optional(7);const auto optional_result=run(optional,root/"optional_goal");
    require(optional_result.success,optional_result.reason);
    const auto optional_pool=read(optional_result.directory/"candidate_pool.json");
    require(optional_pool["candidates"][0]["goal_x"].is_null() &&
      optional_pool["candidates"][0]["position_source"]=="CENTER_FALLBACK","optional goal null/fallback");
    const auto interrupted=export_fixed_problem(b,fixture.config,fixture.currency,root/"interrupted",C1_VALIDATOR_SCRIPT,
      [](){throw std::runtime_error("deterministic interrupted export");});
    require(!interrupted.success && fs::is_empty(root/"interrupted"),"T8 exception published partial problem");
    const pid_t pid=fork();require(pid>=0,"fork interruption fixture");
    if (pid==0) {
      export_fixed_problem(b,fixture.config,fixture.currency,root/"abrupt",C1_VALIDATOR_SCRIPT,[](){_exit(19);});_exit(20);
    }
    int status{};waitpid(pid,&status,0);require(WIFEXITED(status) && WEXITSTATUS(status)==19,"T8 abrupt fixture did not execute");
    for (const auto & entry:fs::directory_iterator(root/"abrupt")) {
      require(entry.path().filename().string().rfind(".staging_",0)==0,"T8 interrupted formal directory");
    }
    Fixture empty(0,0);Fixture bad_revision(0,3,true);
    auto bad=b;bad.source_identity.map_snapshot_id++;
    require(!export_fixed_problem(bad,fixture.config,fixture.currency,root/"bad",C1_VALIDATOR_SCRIPT).success,"T9 forged bundle");
    bad.joint_snapshot.reset();require(!export_fixed_problem(bad,fixture.config,fixture.currency,root/"bad",C1_VALIDATOR_SCRIPT).success,"T9 null joint");
    auto stale=fixture.currency;stale.current=false;
    require(!export_fixed_problem(b,fixture.config,stale,root/"bad",C1_VALIDATOR_SCRIPT).success,"T9 noncurrent export");
    Json evidence={{"normal_directory",result.directory.string()},{"root",root.string()},
      {"producer_checks",{{"T1","PASS"},{"T2","PASS"},{"T4","PASS"},{"T5","PASS"},{"T6","PASS"},{"T8","PASS"},{"T9","PASS"}}}};
    std::ofstream("tag_ch2_c1_producer.json")<<evidence.dump(2)<<'\n';
    std::cout<<"PASS C1 deterministic production exporter checks\n";
  } catch (const std::exception & error) {std::cerr<<error.what()<<'\n';return 1;}
}
