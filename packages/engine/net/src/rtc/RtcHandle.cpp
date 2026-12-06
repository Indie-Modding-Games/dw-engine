#include "rtc/RtcHandle.hpp"

#include <rtc/rtc.h>

namespace dwe::net {

RtcHandle::~RtcHandle() {
  if (id_ < 0) {
    return;
  }
  rtcSetUserPointer(id_, nullptr);
  if (kind_ == Kind::DataChannel) {
    rtcDeleteDataChannel(id_);
  } else {
    rtcDeletePeerConnection(id_);
  }
}

} // namespace dwe::net
