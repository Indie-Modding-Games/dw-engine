#include <ChannelPeerLink.hpp>
#include <NetLoopback.hpp>

namespace dwe::net {

class LoopbackNetwork::End final : public DatagramLink {
public:
  End(LoopbackNetwork& network, std::size_t side) : network_{&network}, side_{side} {}

  void send(std::span<const std::uint8_t> datagram) override {
    network_->wire_.post(side_, network_->now_, datagram);
  }

  std::optional<Bytes> receive() override { return network_->wire_.take(side_, network_->now_); }

private:
  LoopbackNetwork* network_;
  std::size_t side_;
};

LoopbackNetwork::LoopbackNetwork(LinkConditions conditions, std::uint32_t seed)
    : wire_{conditions, seed} {
  ends_.at(0) = std::make_unique<End>(*this, 0);
  ends_.at(1) = std::make_unique<End>(*this, 1);
  links_.at(0) = std::make_unique<ChannelPeerLink>(*ends_.at(0), "TEST");
  links_.at(1) = std::make_unique<ChannelPeerLink>(*ends_.at(1), "TEST");
}

LoopbackNetwork::~LoopbackNetwork() = default;

DatagramLink& LoopbackNetwork::peer(std::size_t side) {
  return *ends_.at(side);
}

PeerLink& LoopbackNetwork::link(std::size_t side) {
  return *links_.at(side);
}

void LoopbackNetwork::advance(Millis elapsed) {
  now_ += elapsed;
  // A peer busy elsewhere still has its transport running, as a real one does on its own threads
  // (the peers poll on the network's clock).
  for (const std::unique_ptr<ChannelPeerLink>& link : links_) {
    if (link) {
      link->serviceWhileBusy(now_);
    }
  }
}

} // namespace dwe::net
