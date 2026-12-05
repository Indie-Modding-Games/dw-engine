#pragma once

namespace dwe::net {

// A libdatachannel id that is deleted with its owner: the user pointer is cleared first, so a late
// callback finds nothing.
class RtcHandle {
public:
  enum class Kind { PeerConnection, DataChannel };

  explicit RtcHandle(Kind kind) : kind_{kind} {}
  ~RtcHandle();
  RtcHandle(const RtcHandle&) = delete;
  RtcHandle& operator=(const RtcHandle&) = delete;
  RtcHandle(RtcHandle&&) = delete;
  RtcHandle& operator=(RtcHandle&&) = delete;

  void reset(int id) { id_ = id; }
  [[nodiscard]] int id() const { return id_; }
  [[nodiscard]] bool valid() const { return id_ >= 0; }

private:
  Kind kind_;
  int id_ = -1;
};

} // namespace dwe::net
