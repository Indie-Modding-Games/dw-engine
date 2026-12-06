#include <CoreLog.hpp>
#include <NetTrustedRoots.hpp>
#include <RtcPeerLink.hpp>

#include <rtc/rtc.h>

#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <utility>

namespace dwe::net {

namespace {

// The WebSocket's side: its state and the texts that came.
struct SocketBox {
  std::mutex mutex;
  SocketState state = SocketState::Connecting;
  std::deque<std::string> texts;
};

void RTC_API onSocketOpen(int /*id*/, void* pointer) {
  if (auto* box = static_cast<SocketBox*>(pointer)) {
    const std::scoped_lock lock{box->mutex};
    box->state = SocketState::Open;
  }
}

void RTC_API onSocketClosed(int /*id*/, void* pointer) {
  if (auto* box = static_cast<SocketBox*>(pointer)) {
    const std::scoped_lock lock{box->mutex};
    if (box->state != SocketState::Failed) {
      box->state = SocketState::Closed;
    }
  }
}

void RTC_API onSocketError(int /*id*/, const char* error, void* pointer) {
  core::logWarning("versus: the signaling server: {}", error);
  if (auto* box = static_cast<SocketBox*>(pointer)) {
    const std::scoped_lock lock{box->mutex};
    box->state = SocketState::Failed;
  }
}

void RTC_API onSocketMessage(int /*id*/, const char* message, int size, void* pointer) {
  auto* box = static_cast<SocketBox*>(pointer);
  // A negative size is a text message, zero-terminated.
  if (box == nullptr || size >= 0) {
    return;
  }
  const std::scoped_lock lock{box->mutex};
  box->texts.emplace_back(message);
}

class WebSocketSignal final : public SignalSocket {
public:
  WebSocketSignal(const std::string& url, const std::string& trustedRoots) {
    // A wss:// server's certificate must be valid for its host and chain up to one of these
    // roots, or the socket fails (vendors/vcpkg-ports/libdatachannel/ws-ca-certificates.patch).
    rtcWsConfiguration configuration{};
    configuration.caCertificatePemFile = trustedRoots.c_str();
    socket_ = rtcCreateWebSocketEx(url.c_str(), &configuration);
    if (socket_ < 0) {
      core::logWarning("versus: cannot open {} ({})", url, socket_);
      box_->state = SocketState::Failed;
      return;
    }
    rtcSetUserPointer(socket_, box_.get());
    rtcSetOpenCallback(socket_, onSocketOpen);
    rtcSetClosedCallback(socket_, onSocketClosed);
    rtcSetErrorCallback(socket_, onSocketError);
    rtcSetMessageCallback(socket_, onSocketMessage);
  }

  ~WebSocketSignal() override {
    if (socket_ >= 0) {
      rtcSetUserPointer(socket_, nullptr);
      rtcDeleteWebSocket(socket_);
    }
  }
  WebSocketSignal(const WebSocketSignal&) = delete;
  WebSocketSignal& operator=(const WebSocketSignal&) = delete;
  WebSocketSignal(WebSocketSignal&&) = delete;
  WebSocketSignal& operator=(WebSocketSignal&&) = delete;

  void send(std::string text) override {
    if (socket_ >= 0 && rtcIsOpen(socket_)) {
      // A negative size sends a zero-terminated text.
      rtcSendMessage(socket_, text.c_str(), -1);
    }
  }

  std::optional<std::string> receive() override {
    const std::scoped_lock lock{box_->mutex};
    if (box_->texts.empty()) {
      return std::nullopt;
    }
    std::string text = std::move(box_->texts.front());
    box_->texts.pop_front();
    return text;
  }

  [[nodiscard]] SocketState state() const override {
    const std::scoped_lock lock{box_->mutex};
    return box_->state;
  }

  void close() override {
    if (socket_ >= 0) {
      rtcClose(socket_);
    }
  }

private:
  std::unique_ptr<SocketBox> box_ = std::make_unique<SocketBox>();
  int socket_ = -1;
};

} // namespace

std::unique_ptr<SignalSocket> openWebSocket(const std::string& url) {
  return openWebSocketTrusting(url, trustedSignalRoots());
}

std::unique_ptr<SignalSocket> openWebSocketTrusting(const std::string& url,
                                                    const std::string& trustedRoots) {
  return std::make_unique<WebSocketSignal>(url, trustedRoots);
}

} // namespace dwe::net
