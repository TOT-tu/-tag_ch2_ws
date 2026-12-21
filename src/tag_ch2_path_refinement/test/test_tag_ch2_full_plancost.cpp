#include "tag_ch2_path_refinement/tag_ch2_full_plancost.hpp"

#include <cassert>
#include <cmath>
#include <cstddef>
#include <deque>
#include <string>

namespace
{
using namespace tag_ch2;

FullPlancostInput input(std::size_t count = 3U)
{
  FullPlancostInput value;
  value.session_id = "s"; value.batch_id = 7U; value.source_revision = "rev";
  value.frame_id = "map"; value.epoch = 2U; value.geometry = {20U, 20U, 0.05, 0.0, 0.0, 0.0, "map"};
  value.robot_position = {0.0, 0.0}; value.robot_heading_rad = 0.0; value.robot_heading_valid = true;
  for (std::size_t i = 0; i < count; ++i) {value.candidates.push_back({100U + i, {1.0 + i, 0.0}});}
  return value;
}

FullPlancostQuery planner(double base = 1.0)
{
  return [base](std::size_t source, std::size_t target, const FullPlancostInput & value) {
    FullPlancostRelationResult result;
    result.status = FullPlancostRelationStatus::PLANNED;
    result.source_node = source; result.target_node = target;
    result.session_id = value.session_id; result.batch_id = value.batch_id;
    result.frame_id = value.frame_id; result.epoch = value.epoch;
    result.path_length_m = base + static_cast<double>((source + target) % 3U);
    result.action_terminal_confirmed = true; result.cleanup_confirmed = true;
    return result;
  };
}

void test_geometry_classification()
{
  auto value = input();
  RollingDecisionValidity validity;
  validity.frozen_geometry = value.geometry; validity.current_geometry = value.geometry;
  validity.frozen_content_version = 3U; validity.current_content_version = 4U;
  assert(validity.classify() == RollingMapChange::CONTENT_UPDATED);
  validity.current_geometry.width++;
  assert(validity.classify() == RollingMapChange::GEOMETRY_REBUILD_REQUIRED);
  validity.frame_matches = false;
  assert(validity.classify() == RollingMapChange::FRAME_OR_EPOCH_INVALID);
  validity.source_present = false;
  assert(validity.classify() == RollingMapChange::SOURCE_INVALID);
}

void test_full_matrix_and_modes()
{
  for (const auto mode : {FullPlancostMode::DP, FullPlancostMode::DISTANCE_ADVANTAGE,
      FullPlancostMode::DIRECTION, FullPlancostMode::DISTANCE_AND_DIRECTION}) {
    auto value = input(); FullPlancostConfig config; config.planning_horizon = 2U; config.mode = mode;
    const auto result = run_full_plancost(value, config, planner());
    assert(result.status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(result.expected_relation_count == 9U);
    assert(result.submitted_queries == 9U);
    assert(result.relation_results.size() == 9U);
    assert(result.selected_first != 0U && result.selected_sequence.size() == 2U);
  }
}

void test_unknown_is_not_matrix()
{
  auto value = input(2U); FullPlancostConfig config; config.planning_horizon = 1U;
  const auto result = run_full_plancost(value, config,
    [](std::size_t source, std::size_t target, const FullPlancostInput & input_value) {
      auto item = planner()(source, target, input_value);
      if (source == 0U && target == 2U) {
        item.status = FullPlancostRelationStatus::UNKNOWN;
        item.reason = "PLANNER_FAILURE";
      }
      return item;
    });
  assert(result.status == FullPlancostDecisionStatus::PARTIAL_MATRIX_UNUSABLE);
  assert(result.matrix_status == "PARTIAL_MATRIX");

  const auto cleanup_fail = run_full_plancost(value, config,
    [](std::size_t source, std::size_t target, const FullPlancostInput & input_value) {
      auto item = planner()(source, target, input_value);
      if (source == 0U && target == 2U) {item.cleanup_confirmed = false;}
      return item;
    });
  assert(cleanup_fail.status == FullPlancostDecisionStatus::SAFETY_BLOCKED);
}

void test_geometry_rebuild_requeries()
{
  auto value = input(2U); FullPlancostConfig config; config.planning_horizon = 1U;
  std::size_t probes = 0U; std::size_t queries = 0U;
  auto rebuilt = value; rebuilt.geometry.width = 21U;
  const auto result = run_full_plancost(value, config,
    [&queries](std::size_t source, std::size_t target, const FullPlancostInput & input_value) {
      ++queries; return planner()(source, target, input_value);
    },
    [&probes]() {
      RollingDecisionValidity validity;
      validity.frozen_geometry = {20U, 20U, 0.05, 0.0, 0.0, 0.0, "map"};
      validity.current_geometry = probes++ == 0U ? RollingGeometry{21U, 20U, 0.05, 0.0, 0.0, 0.0, "map"} : validity.frozen_geometry;
      return validity;
    },
    [rebuilt]() -> std::optional<FullPlancostInput> {return rebuilt;}, [] {return true;});
  assert(result.status == FullPlancostDecisionStatus::DECISION_SELECTED);
  assert(result.geometry_rebuild_count == 1U); assert(queries == 4U);
}
void v641()
{
  const std::vector<Point2d> p{{0,0},{0,0},{0.5,0},{0.5,2}};
  assert(std::abs(*initial_bearing(p) - std::atan2(0.25,0.5)) < 1e-10);
  assert(path_prefix(p,1).back().y == 0.5);
  assert(!initial_bearing({{0,0},{0.2,0}}));
  assert(!initial_bearing({{0,0},{0.35,0},{0,0}}));
  assert(!initial_bearing({{0,0},{NAN,0}}));
  assert(initial_bearing({{0,0},{0.4,0}}).value()==0);
  for (size_t h : {3U,4U}) {
    FullPlancostConfig c; c.planning_horizon=h;
    const auto r=run_full_plancost(input(4),c,planner());
    assert(r.submitted_queries==16 && r.selected_sequence.size()==h);
  }
  FullPlancostConfig c; c.planning_horizon=1;
  const double pi=std::acos(-1.0);
  auto run=[&](double second, bool missing=false, bool heading=true) {
      auto v=input(2); v.robot_heading_valid=heading;
      auto r=run_full_plancost(v,c,[&](size_t i,size_t j,const auto & in) {
          auto e=planner()(i,j,in);
          e.path_length_m=i==0 ? 5.0 : (i==1 ? 10.0 : 5.0);
          if (i==0 && !(missing && j==2)) {
            const auto a=j==1 ? pi : second;
            e.path={{0,0},{std::cos(a),std::sin(a)}};
          }
          return e;
        });
      assert(r.submitted_queries==4 && r.first_goal_evaluation);
      return r;
    };
  assert(run(0).selected_first==1);
  c.path_tangent=true;
  assert(run(0).selected_first==1);
  c.reverse_guard=true;
  auto r=run(2*pi/3);
  assert(r.selected_first==2 && r.first_goal_evaluation->candidates.front().reverse_excluded);
  assert(run(pi).selected_first==1);
  assert(run(0,true).selected_first==1 && run(0,false,false).selected_first==1);
  auto gated = [&](double heading, bool valid=true) {
      auto v=input(2); v.robot_heading_valid=valid;
      return run_full_plancost(v,c,[&](size_t i,size_t j,const auto & in) {
          auto e=planner()(i,j,in);
          e.path_length_m=i==0 ? (j==1 ? 5.0 : 5.2) : (i==1 ? 5.0 : 10.0);
          if (!i) {
            const double a=j==1 ? pi/3 : heading;
            e.path={{0,0},{std::cos(a),std::sin(a)}};
          }
          return e;
        }).selected_first;
    };
  assert(gated(pi/2)==2);
  c.da_direction_gate=true;
  assert(gated(pi/2)==1 && gated(pi/3)==1 && gated(0)==2);
  assert(gated(0,false)==1 && run(0).selected_first==2);
  c.da_direction_gate=false;
  c.mode=FullPlancostMode::DIRECTION; c.reverse_guard=false;
  assert(run(0).selected_first==2);
  c.path_tangent=false;
  assert(run(0).selected_first==1);
}
}  // namespace

int main()
{
  v641(); test_geometry_classification(); test_full_matrix_and_modes(); test_unknown_is_not_matrix();
  test_geometry_rebuild_requeries();
  return 0;
}
