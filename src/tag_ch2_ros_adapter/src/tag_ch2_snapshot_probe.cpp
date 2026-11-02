#include "tag_ch2_ros_adapter/tag_ch2_map_snapshot.hpp"
#include "tag_ch2_path_refinement/tag_ch2_risk_features.hpp"

#include <rclcpp/rclcpp.hpp>

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace tag_ch2::ros_adapter
{
namespace
{
const char * risk_status(RiskFeatureStatus status)
{
  switch (status) {
    case RiskFeatureStatus::VALID: return "VALID";
    case RiskFeatureStatus::TRUNCATED: return "TRUNCATED";
    case RiskFeatureStatus::EMPTY_CORRIDOR: return "EMPTY_CORRIDOR";
    case RiskFeatureStatus::NO_VALID_COST: return "NO_VALID_COST";
  }
  return "UNKNOWN";
}

template<typename T>
void optional_csv(std::ostream & out, const std::optional<T> & value)
{
  if (value) {out << *value;}
}

std::int64_t ns(double seconds)
{
  if (!std::isfinite(seconds) || seconds < 0 || seconds > 1.0e6) {
    throw std::invalid_argument("duration must be finite and in [0, 1e6] seconds");
  }
  return static_cast<std::int64_t>(seconds * 1.0e9);
}

bool same_result(const RiskFeatureResult & a, const RiskFeatureResult & b)
{
  return a.status == b.status && a.corridor.cell_indices == b.corridor.cell_indices &&
         a.occupied_ratio == b.occupied_ratio && a.unknown_ratio == b.unknown_ratio &&
         a.cost_exposure == b.cost_exposure && a.risk_score == b.risk_score &&
         a.valid_cost_sample_count == b.valid_cost_sample_count &&
         a.cost_sample_coverage == b.cost_sample_coverage &&
         a.cost_features.mapped_cost_indices == b.cost_features.mapped_cost_indices;
}

template<typename Grid>
std::vector<int> values(const Grid & grid)
{
  std::vector<int> result;
  result.reserve(grid.cell_count());
  for (std::size_t i = 0; i < grid.cell_count(); ++i) {result.push_back(grid.value(i));}
  return result;
}
}  // namespace

// Diagnostic only: no publishers, planner clients, frontier extraction or goal dispatch.
class SnapshotProbe : public rclcpp::Node
{
public:
  SnapshotProbe() : Node("tag_ch2_snapshot_probe")
  {
    if (!get_parameter("use_sim_time").as_bool()) {
      throw std::invalid_argument("this bookstore validation node requires use_sim_time=true");
    }
    const auto occupancy_topic = declare_parameter<std::string>("occupancy_topic", "/map");
    const auto raw_cost_topic = declare_parameter<std::string>(
      "raw_cost_topic", "/global_costmap/costmap_raw");
    if (occupancy_topic.empty() || raw_cost_topic.empty() ||
      occupancy_topic == raw_cost_topic || raw_cost_topic == "/global_costmap/costmap")
    {
      throw std::invalid_argument("provide distinct occupancy and complete raw Costmap topics");
    }
    FreshnessPolicy policy;
    policy.max_occupancy_age_ns = ns(declare_parameter("max_occupancy_age_s", 5.0));
    policy.max_cost_age_ns = ns(declare_parameter("max_cost_age_s", 5.0));
    policy.max_timestamp_delta_ns = ns(declare_parameter("max_timestamp_delta_s", 2.0));
    policy.future_tolerance_ns = ns(declare_parameter("future_tolerance_s", 0.25));
    duration_ = declare_parameter("duration_s", 30.0);
    if (ns(duration_) == 0) {throw std::invalid_argument("duration_s must be positive");}
    store_ = std::make_unique<MapSnapshotStore>(policy);
    rcl_jump_threshold_t jump_threshold{};
    jump_threshold.on_clock_change = false;
    jump_threshold.min_backward.nanoseconds = -1;
    clock_jump_handler_ = get_clock()->create_jump_callback(nullptr,
      [this](const rcl_time_jump_t &) {store_->notify_time_reset();}, jump_threshold);
    weights_ = {declare_parameter("alpha_occupied", 0.4), declare_parameter("alpha_unknown", 0.2),
      declare_parameter("alpha_navigation_cost", 0.4)};
    validate_risk_weights(weights_);
    threshold_ = declare_parameter("occupied_threshold", 65);
    if (threshold_ < 0 || threshold_ > 100) {throw std::invalid_argument("invalid threshold");}
    const auto directory = declare_parameter<std::string>("output_directory", "tag_ch2_live_evidence");
    std::filesystem::create_directories(directory);
    snapshots_.open(directory + "/tag_ch2_snapshot_versions.csv");
    risks_.open(directory + "/tag_ch2_live_risks.csv");
    summary_path_ = directory + "/tag_ch2_live_summary.json";
    if (!snapshots_ || !risks_) {throw std::runtime_error("cannot open diagnostic outputs");}
    snapshots_.exceptions(std::ios::badbit | std::ios::failbit);
    risks_.exceptions(std::ios::badbit | std::ios::failbit);
    snapshots_ << std::setprecision(17);
    risks_ << std::setprecision(17);
    snapshots_ << "event,epoch,occupancy_receive,occupancy_content,cost_receive,cost_content,"
               << "snapshot_id,simulation_ns,occupancy_stamp_ns,cost_stamp_ns,delta_ns,status,"
               << "occupancy_frame,cost_frame\n";
    risks_ << "label,relation,snapshot_id,epoch,occupancy_receive,occupancy_content,cost_receive,"
           << "cost_content,start_x,start_y,end_x,end_y,half_width,cells,status,rho_occ,rho_unk,"
           << "rho_cost,risk,valid_cost_samples,cost_coverage,diagnostic\n";
    const auto qos = rclcpp::QoS(rclcpp::KeepLast(10)).reliable().transient_local();
    occupancy_subscription_ = create_subscription<nav_msgs::msg::OccupancyGrid>(occupancy_topic,
      qos, [this](nav_msgs::msg::OccupancyGrid::ConstSharedPtr message) {
        try {
          store_->receive_occupancy(*message, get_clock()->now().nanoseconds());
          log_versions("occupancy_receive", nullptr, "ACCEPTED");
        } catch (const std::exception & error) {
          ++rejected_messages_;
          RCLCPP_WARN(get_logger(), "occupancy message rejected: %s", error.what());
          log_versions("occupancy_rejected", nullptr, "REJECTED");
        }
      });
    cost_subscription_ = create_subscription<nav2_msgs::msg::Costmap>(raw_cost_topic, qos,
      [this](nav2_msgs::msg::Costmap::ConstSharedPtr message) {
        try {
          store_->receive_cost(*message, get_clock()->now().nanoseconds());
          log_versions("cost_receive", nullptr, "ACCEPTED");
        } catch (const std::exception & error) {
          ++rejected_messages_;
          RCLCPP_WARN(get_logger(), "raw Costmap rejected: %s", error.what());
          log_versions("cost_rejected", nullptr, "REJECTED");
        }
      });
    started_ = std::chrono::steady_clock::now();
    timer_ = create_wall_timer(std::chrono::seconds(1), [this]() {tick();});
    RCLCPP_INFO(get_logger(), "read-only dual-map probe; %s + %s; no planning goals",
      occupancy_topic.c_str(), raw_cost_topic.c_str());
  }

  bool passed() const {return passed_;}

private:
  struct Relation {std::string name; Point2d start; Point2d end; double radius;};

  void log_versions(const char * event, const MapSnapshot * snapshot, const char * status)
  {
    const auto version = store_->counters();
    snapshots_ << event << ',' << version.epoch << ',' << version.occupancy_receive << ','
               << version.occupancy_content << ',' << version.cost_receive << ','
               << version.cost_content << ',' << (snapshot ? snapshot->snapshot_id : 0) << ','
               << get_clock()->now().nanoseconds() << ',';
    if (snapshot) {
      snapshots_ << snapshot->occupancy->metadata.stamp_ns << ',' << snapshot->cost->metadata.stamp_ns
                 << ',' << snapshot->timestamp_delta_ns << ',' << status << ','
                 << std::quoted(snapshot->occupancy->metadata.frame_id) << ','
                 << std::quoted(snapshot->cost->metadata.frame_id) << '\n';
    } else {snapshots_ << ",,," << status << ",,\n";}
    snapshots_.flush();
  }

  RiskFeatureResult evaluate(const MapSnapshot & snapshot, const Relation & relation)
  {
    return compute_corridor_risk(*snapshot.occupancy->grid, *snapshot.cost->grid,
      relation.start, relation.end, relation.radius, threshold_, weights_, workspace_);
  }

  std::vector<Relation> choose_relations(const MapSnapshot & snapshot)
  {
    const auto & grid = *snapshot.occupancy->grid;
    const auto & geometry = grid.geometry();
    std::vector<Relation> result;
    // Test-only artificial relations. Searching grid centers is solely to choose
    // a sample; feature computation always calls the existing core entry point.
    std::size_t attempts = 0;
    for (std::size_t i = 0; i < grid.cell_count() && attempts < 512; ++i) {
      if (grid.value(i) != 0) {continue;}
      const auto cell = cell_from_linear_index(geometry, i);
      if (cell.col < 2 || cell.row < 2 || cell.col + 2 >= geometry.width ||
        cell.row + 2 >= geometry.height) {continue;}
      const auto center = cell_center_world(geometry, cell);
      Relation candidate{"known_free_point", center, center, 0};
      const auto risk = evaluate(snapshot, candidate);
      ++attempts;
      if (risk.status != RiskFeatureStatus::VALID) {continue;}
      result = {candidate};
      const auto next_center = cell_center_world(geometry, {cell.col + 1, cell.row});
      result.push_back({"nearby_segment", center, next_center, 0});
      if (risk.cost_exposure == 0.0) {break;}
    }
    const double h = geometry.resolution;
    result.push_back({"boundary_truncated", map_local_to_world(geometry, {0, h}),
      map_local_to_world(geometry, {h, h}), h});
    const auto vertex = map_local_to_world(geometry, {h, h});
    result.push_back({"grid_vertex_empty", vertex, vertex, 0});
    const auto corner = cell_center_world(geometry, {0, 0});
    result.push_back({"corner_sample_may_have_no_valid_cost", corner, corner, 0});
    return result;
  }

  void risk_row(const MapSnapshot & snapshot, const Relation & relation,
    const RiskFeatureResult & result)
  {
    risks_ << "Synthetic relation on live ROS map," << relation.name << ','
           << snapshot.snapshot_id << ',' << snapshot.epoch << ','
           << snapshot.occupancy->receive_version << ',' << snapshot.occupancy->content_version << ','
           << snapshot.cost->receive_version << ',' << snapshot.cost->content_version << ','
           << relation.start.x << ',' << relation.start.y << ',' << relation.end.x << ','
           << relation.end.y << ',' << relation.radius << ',' << result.corridor_cell_count << ','
           << risk_status(result.status) << ',';
    optional_csv(risks_, result.occupied_ratio); risks_ << ',';
    optional_csv(risks_, result.unknown_ratio); risks_ << ',';
    optional_csv(risks_, result.cost_exposure); risks_ << ',';
    optional_csv(risks_, result.risk_score); risks_ << ',' << result.valid_cost_sample_count << ',';
    optional_csv(risks_, result.cost_sample_coverage);
    risks_ << ',' << std::quoted(result.diagnostic) << '\n';
  }

  void tick()
  {
    try {
      auto capture = store_->capture(get_clock()->now().nanoseconds());
      log_versions("capture", capture.snapshot.get(), to_string(capture.status));
      if (capture.snapshot) {
        const auto & snapshot = *capture.snapshot;
        if (!store_->is_current_epoch(snapshot)) {throw std::logic_error("stale epoch");}
        for (const auto & relation : choose_relations(snapshot)) {
          const auto first = evaluate(snapshot, relation);
          const auto repeat = evaluate(snapshot, relation);
          if (!same_result(first, repeat)) {throw std::logic_error("snapshot repeat risk differs");}
          ++repeat_checks_;
          if (first.status == RiskFeatureStatus::VALID) {++valid_risks_;}
          ++risk_count_;
          risk_row(snapshot, relation, first);
          if (!frozen_ && first.status == RiskFeatureStatus::VALID) {
            frozen_ = capture.snapshot;
            frozen_relation_ = relation;
            frozen_risk_ = first;
            frozen_occupancy_values_ = values(*snapshot.occupancy->grid);
            frozen_cost_values_ = values(*snapshot.cost->grid);
          }
        }
        risks_.flush();
      }
      if (std::chrono::duration<double>(std::chrono::steady_clock::now() - started_).count()
        >= duration_)
      {
        finish();
        rclcpp::shutdown();
      }
    } catch (const std::exception & error) {
      RCLCPP_ERROR(get_logger(), "probe verification failed: %s", error.what());
      rclcpp::shutdown();
    }
  }

  void finish()
  {
    const auto counters = store_->counters();
    bool unchanged = false;
    bool repeated = false;
    bool received_after_freeze = false;
    if (frozen_) {
      unchanged = frozen_occupancy_values_ == values(*frozen_->occupancy->grid) &&
        frozen_cost_values_ == values(*frozen_->cost->grid);
      repeated = same_result(frozen_risk_, evaluate(*frozen_, frozen_relation_));
      received_after_freeze = counters.occupancy_receive > frozen_->occupancy->receive_version &&
        counters.cost_receive > frozen_->cost->receive_version;
      std::ofstream maps(std::filesystem::path(summary_path_).parent_path() /
        "tag_ch2_adapted_maps.csv");
      maps << std::setprecision(17)
           << "map,frame,stamp_ns,load_ns,update_ns,receive_version,content_version,epoch,"
           << "width,height,resolution,origin_x,origin_y,origin_z,qx,qy,qz,qw,yaw,cells,"
           << "minimum,maximum,count_zero,count_unknown,count_occupied_65,count_253,count_254\n";
      auto save = [&](const char * name, const auto & record, bool is_occupancy) {
          const auto & grid = *record.grid;
          const auto & geometry = grid.geometry();
          int minimum = 256, maximum = -2;
          std::size_t zero = 0, unknown = 0, occupied = 0, count253 = 0, count254 = 0;
          for (std::size_t i = 0; i < grid.cell_count(); ++i) {
            const int value = grid.value(i);
            minimum = std::min(minimum, value); maximum = std::max(maximum, value);
            zero += value == 0;
            unknown += value == (is_occupancy ? -1 : 255);
            occupied += is_occupancy && value >= 65;
            count253 += value == 253; count254 += value == 254;
          }
          maps << name << ',' << std::quoted(record.metadata.frame_id) << ','
               << record.metadata.stamp_ns << ',' << record.metadata.map_load_time_ns << ','
               << record.metadata.update_time_ns << ',' << record.receive_version << ','
               << record.content_version << ',' << record.epoch << ',' << geometry.width << ','
               << geometry.height << ',' << geometry.resolution << ',' << geometry.origin.x << ','
               << geometry.origin.y << ',' << record.metadata.origin_z << ',';
          for (double value : record.metadata.quaternion_xyzw) {maps << value << ',';}
          maps << geometry.yaw << ',' << grid.cell_count() << ',' << minimum << ',' << maximum
               << ',' << zero << ',' << unknown << ',' << occupied << ',' << count253 << ','
               << count254 << '\n';
        };
      save("occupancy", *frozen_->occupancy, true);
      save("raw_cost", *frozen_->cost, false);
      if (!maps) {throw std::runtime_error("cannot save adapted map metadata");}
    }
    passed_ = frozen_ && unchanged && repeated && received_after_freeze && valid_risks_ > 0 &&
      rejected_messages_ == 0;
    std::ofstream summary(summary_path_);
    summary << std::boolalpha
            << "{\n  \"label\": \"Synthetic relation on live ROS map\",\n"
            << "  \"passed\": " << passed_ << ",\n"
            << "  \"occupancy_receive\": " << counters.occupancy_receive << ",\n"
            << "  \"occupancy_content\": " << counters.occupancy_content << ",\n"
            << "  \"cost_receive\": " << counters.cost_receive << ",\n"
            << "  \"cost_content\": " << counters.cost_content << ",\n"
            << "  \"epoch\": " << counters.epoch << ",\n"
            << "  \"snapshots\": " << counters.snapshots << ",\n"
            << "  \"risk_results\": " << risk_count_ << ",\n"
            << "  \"valid_risk_results\": " << valid_risks_ << ",\n"
            << "  \"repeat_checks\": " << repeat_checks_ << ",\n"
            << "  \"old_snapshot_values_unchanged\": " << unchanged << ",\n"
            << "  \"old_snapshot_risk_unchanged\": " << repeated << ",\n"
            << "  \"new_messages_after_freeze\": " << received_after_freeze << ",\n"
            << "  \"rejected_messages\": " << rejected_messages_ << "\n}\n";
    if (!summary) {throw std::runtime_error("cannot save live summary");}
    RCLCPP_INFO(get_logger(), "live probe passed=%s; snapshots=%lu risks=%lu valid=%lu",
      passed_ ? "true" : "false", static_cast<unsigned long>(counters.snapshots),
      static_cast<unsigned long>(risk_count_), static_cast<unsigned long>(valid_risks_));
  }

  std::unique_ptr<MapSnapshotStore> store_;
  rclcpp::JumpHandler::SharedPtr clock_jump_handler_;
  FastCorridorWorkspace workspace_;
  RiskWeights weights_;
  int threshold_{};
  double duration_{};
  bool passed_{};
  std::chrono::steady_clock::time_point started_;
  std::ofstream snapshots_, risks_;
  std::string summary_path_;
  rclcpp::Subscription<nav_msgs::msg::OccupancyGrid>::SharedPtr occupancy_subscription_;
  rclcpp::Subscription<nav2_msgs::msg::Costmap>::SharedPtr cost_subscription_;
  rclcpp::TimerBase::SharedPtr timer_;
  std::shared_ptr<const MapSnapshot> frozen_;
  Relation frozen_relation_;
  RiskFeatureResult frozen_risk_;
  std::vector<int> frozen_occupancy_values_, frozen_cost_values_;
  std::uint64_t risk_count_{}, valid_risks_{}, repeat_checks_{}, rejected_messages_{};
};
}  // namespace tag_ch2::ros_adapter

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  try {
    auto node = std::make_shared<tag_ch2::ros_adapter::SnapshotProbe>();
    rclcpp::spin(node);
    const bool passed = node->passed();
    if (rclcpp::ok()) {rclcpp::shutdown();}
    return passed ? 0 : 1;
  } catch (const std::exception & error) {
    std::cerr << "snapshot probe startup failure: " << error.what() << '\n';
    rclcpp::shutdown();
    return 1;
  }
}
