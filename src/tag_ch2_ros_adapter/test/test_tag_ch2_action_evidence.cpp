#include "tag_ch2_ros_adapter/tag_ch2_action_evidence.hpp"

#include <fstream>
#include <functional>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

using namespace tag_ch2::ros_adapter;
using Json = nlohmann::json;

namespace
{
void require(bool condition, const std::string & message)
{
  if (!condition) {throw std::runtime_error(message);}
}

PlannerActionExecutionResult action(
  std::string terminal, std::optional<std::int32_t> error, bool timeout_locked,
  PlannerQueryStatus status, CleanupStatus cleanup, bool confirmed = true)
{
  PlannerActionExecutionResult value;
  value.submission = PlannerActionSubmission::SUBMITTED;
  value.state = cleanup == CleanupStatus::UNCONFIRMED ?
    PlannerActionState::CLEANUP_UNCONFIRMED : PlannerActionState::TERMINAL;
  value.goal_sent = true;
  value.goal_accepted = true;
  value.action_terminal_confirmed = confirmed;
  value.observed_action_terminal = terminal.empty() ? std::nullopt : std::optional<std::string>(terminal);
  value.observed_planner_error_code = error;
  value.timeout_locked = timeout_locked;
  value.status = status;
  value.execution.raw_action_terminal = terminal;
  value.execution.planner_error_code = error.value_or(-1);
  value.execution.status = status == PlannerQueryStatus::SUCCESS ? PlannerExecutionStatus::SUCCESS :
    status == PlannerQueryStatus::NO_VALID_PATH ? PlannerExecutionStatus::NO_VALID_PATH :
    status == PlannerQueryStatus::TIMEOUT ? PlannerExecutionStatus::TIMEOUT :
    PlannerExecutionStatus::PLANNER_FAILURE;
  value.cleanup = cleanup;
  value.cancel_requested = cleanup == CleanupStatus::CONFIRMED;
  value.cancel_response_received = false;
  value.cancel_response_accepted = false;
  value.reason = "synthetic evidence case";
  return value;
}

void check_common(const Json & value)
{
  require(value.at("effective_query_status").is_string(), "effective status is not JSON string");
  require(value.at("timeout_locked").is_boolean(), "timeout_locked is not JSON boolean");
  require(value.at("cleanup_status").is_number_integer(), "cleanup_status is not JSON integer");
  require(value.at("cancel_requested").is_boolean() &&
    value.at("cancel_response_received").is_boolean() &&
    value.at("cancel_response_accepted").is_boolean(), "cancel fields are not booleans");
  require(value.contains("raw_action_terminal") && value.contains("planner_error_code") &&
    value.contains("status") && value.contains("cleanup"), "historical C2 fields were dropped");
}
}  // namespace

int main()
{
  try {
    const std::vector<std::pair<std::string, PlannerActionExecutionResult>> cases{
      {"SUCCESS", action("SUCCEEDED", 0, false, PlannerQueryStatus::SUCCESS,
                          CleanupStatus::NOT_REQUIRED)},
      {"NO_VALID_PATH", action("ABORTED", 208, false, PlannerQueryStatus::NO_VALID_PATH,
                               CleanupStatus::NOT_REQUIRED)},
      {"PLANNER_TIMEOUT", action("ABORTED", 207, false, PlannerQueryStatus::TIMEOUT,
                                 CleanupStatus::NOT_REQUIRED)},
      {"CLIENT_TIMEOUT_LATE_SUCCESS", action("SUCCEEDED", 0, true, PlannerQueryStatus::TIMEOUT,
                                              CleanupStatus::CONFIRMED)},
      {"NO_OBSERVED_RESULT", action("", std::nullopt, true, PlannerQueryStatus::TIMEOUT,
                                    CleanupStatus::UNCONFIRMED, false)}};
    Json output = Json::array();
    for (const auto & item : cases) {
      const auto serialized = serialize_planner_action_execution_result(item.second);
      check_common(serialized);
      if (item.first == "NO_OBSERVED_RESULT") {
        require(serialized.at("observed_action_terminal").is_null() &&
          serialized.at("observed_planner_error_code").is_null(), "missing observation was guessed");
      } else {
        require(serialized.at("observed_action_terminal").is_string() &&
          serialized.at("observed_planner_error_code").is_number_integer(), "observed evidence type mismatch");
      }
      output.push_back({{"case", item.first}, {"action", serialized}});
      std::cout << "PASS " << item.first << '\n';
    }
    std::ofstream file("c3_action_evidence_cases.json");
    file << output.dump(2) << '\n';
    require(file.good(), "failed to write cross-language action evidence");
  } catch (const std::exception & error) {
    std::cerr << "FAIL: " << error.what() << '\n';
    return 1;
  }
  return 0;
}
