#pragma once

#include <memory>

namespace dwe::modules {

// A dependency a feature can go without (D11): the port another feature gives, or a null object
// that does nothing when that feature is absent, so the feature still works without that part. The
// null object is the port's own Port::Null unless another is named.
template <class Port, class Null = typename Port::Null>
class OptionalPort {
public:
  OptionalPort() : owned_(std::make_unique<Null>()), port_(owned_.get()) {}
  // NOLINTNEXTLINE(google-explicit-constructor,hicpp-explicit-conversions)
  OptionalPort(Port& port) : port_(&port) {}

  // The port when it is given, the null object otherwise.
  [[nodiscard]] static OptionalPort of(Port* port) {
    return port != nullptr ? OptionalPort{*port} : OptionalPort{};
  }

  [[nodiscard]] Port& get() const { return *port_; }
  Port* operator->() const { return port_; }
  [[nodiscard]] bool present() const { return owned_ == nullptr; }

private:
  std::unique_ptr<Port> owned_;
  Port* port_ = nullptr;
};

} // namespace dwe::modules
