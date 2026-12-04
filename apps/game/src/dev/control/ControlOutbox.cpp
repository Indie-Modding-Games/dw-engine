#include "ControlOutbox.hpp"

#include <algorithm>
#include <format>
#include <ranges>
#include <utility>

namespace dwe::app {

void ControlOutbox::reply(std::uint64_t client, std::string_view id, std::string_view fields) {
  replies_.push_back(
      {.client = client, .line = std::format(R"({{"id":{},"ok":true{}}})", id, fields)});
}

void ControlOutbox::fail(std::uint64_t client, std::string_view id, std::string_view problem) {
  replies_.push_back(
      {.client = client,
       .line = std::format(R"({{"id":{},"ok":false,"error":{}}})", id, jsonString(problem))});
}

void ControlOutbox::replyAt(std::uint64_t client, std::string_view id, std::uint64_t until,
                            std::string fields) {
  waits_.push_back(
      {.client = client, .id = std::string{id}, .until = until, .fields = std::move(fields)});
}

ControlShotDone ControlOutbox::replyOnShot(std::uint64_t client, std::string_view id) {
  auto shot =
      std::make_shared<Shot>(Shot{.client = client, .id = std::string{id}, .result = std::nullopt});
  shots_.push_back(shot);
  return [shot](core::Result<std::string> written) { shot->result = std::move(written); };
}

void ControlOutbox::settle(std::uint64_t ticks) {
  const auto done = std::ranges::stable_partition(
      waits_, [ticks](const TickWait& wait) { return wait.until > ticks; });
  for (const TickWait& wait : std::ranges::subrange{done.begin(), done.end()}) {
    reply(wait.client, wait.id, std::format(R"({},"tick":{})", wait.fields, ticks));
  }
  waits_.erase(done.begin(), done.end());
  std::erase_if(shots_, [this, ticks](const std::shared_ptr<Shot>& shot) {
    if (!shot->result) {
      return false;
    }
    if (*shot->result) {
      reply(shot->client, shot->id,
            std::format(R"(,"path":{},"tick":{})", jsonString(**shot->result), ticks));
    } else {
      fail(shot->client, shot->id, shot->result->error().message);
    }
    return true;
  });
}

void ControlOutbox::forget(std::uint64_t client) {
  std::erase_if(waits_, [client](const TickWait& wait) { return wait.client == client; });
  std::erase_if(shots_,
                [client](const std::shared_ptr<Shot>& shot) { return shot->client == client; });
}

std::vector<ControlReply> ControlOutbox::take() {
  return std::exchange(replies_, {});
}

} // namespace dwe::app
