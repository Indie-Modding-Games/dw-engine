#pragma once

// The C++ side of dwe_ui_backend.h: values and keys as C++ types, the checks a host makes before it
// creates a backend, and a backend instance that destroys itself. Header-only, so a backend outside
// dwe needs nothing but this folder.

#include <dwe_ui_backend.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <span>
#include <string>
#include <string_view>
#include <utility>

// Keys compare by entry and indices; at global scope, beside the C type, so lookup finds it
// anywhere.
[[nodiscard]] constexpr bool operator==(const dwe_ui_key& left, const dwe_ui_key& right) {
  return left.entry == right.entry && left.index[0] == right.index[0] &&
         left.index[1] == right.index[1] && left.index[2] == right.index[2];
}

namespace dwe::ui_backend {

// DWE_UI_ABI_PACK and DWE_UI_ABI without the C casts.
[[nodiscard]] constexpr std::uint32_t abiOf(std::uint32_t major, std::uint32_t minor) {
  return (major << 16U) | minor;
}
inline constexpr std::uint32_t Abi = abiOf(DWE_UI_ABI_MAJOR, DWE_UI_ABI_MINOR);

// A key as one number, for maps.
[[nodiscard]] constexpr std::uint64_t keyBits(const dwe_ui_key& key) {
  return (std::uint64_t{key.entry} << 48U) | (std::uint64_t{key.index[0]} << 32U) |
         (std::uint64_t{key.index[1]} << 16U) | std::uint64_t{key.index[2]};
}

[[nodiscard]] constexpr dwe_ui_key keyOf(std::uint64_t bits) {
  return {.entry = static_cast<std::uint16_t>(bits >> 48U),
          .index = {static_cast<std::uint16_t>(bits >> 32U),
                    static_cast<std::uint16_t>(bits >> 16U), static_cast<std::uint16_t>(bits)}};
}

[[nodiscard]] constexpr dwe_ui_value noValue() {
  return dwe_ui_value{.kind = DWE_UI_V_NONE, .flags = 0, .aux = 0, .v = {.u = 0}};
}

[[nodiscard]] constexpr dwe_ui_value boolValue(bool value) {
  return dwe_ui_value{.kind = DWE_UI_V_BOOL, .flags = 0, .aux = 0, .v = {.u = value ? 1U : 0U}};
}

[[nodiscard]] constexpr dwe_ui_value intValue(std::int32_t value) {
  return dwe_ui_value{.kind = DWE_UI_V_INT, .flags = 0, .aux = 0, .v = {.i = value}};
}

[[nodiscard]] constexpr dwe_ui_value numberValue(double value) {
  dwe_ui_value made{.kind = DWE_UI_V_F64, .flags = 0, .aux = 0, .v = {.u = 0}};
  made.v.d = value;
  return made;
}

// A text value that borrows the view's bytes.
[[nodiscard]] constexpr dwe_ui_value textValue(std::string_view text) {
  dwe_ui_value made{.kind = DWE_UI_V_STR, .flags = 0, .aux = 0, .v = {.u = 0}};
  made.v.s = {.data = text.data(), .len = static_cast<std::uint32_t>(text.size())};
  return made;
}

[[nodiscard]] constexpr std::string_view textOf(const dwe_ui_value& value) {
  return value.kind == DWE_UI_V_STR && value.v.s.data != nullptr
             ? std::string_view{value.v.s.data, value.v.s.len}
             : std::string_view{};
}

// A value that keeps its own text, for a backend or a host that holds one past the call.
class OwnedValue {
public:
  OwnedValue() = default;
  explicit OwnedValue(const dwe_ui_value& value) : value_{value} {
    if (value.kind == DWE_UI_V_STR) {
      text_.assign(textOf(value));
      value_.v.s = {.data = text_.data(), .len = static_cast<std::uint32_t>(text_.size())};
    }
  }
  OwnedValue(const OwnedValue& other) : OwnedValue{other.value_} {}
  OwnedValue& operator=(const OwnedValue& other) {
    if (this != &other) {
      *this = OwnedValue{other.value_};
    }
    return *this;
  }
  OwnedValue(OwnedValue&& other) noexcept : OwnedValue{other.value_} {}
  OwnedValue& operator=(OwnedValue&& other) noexcept {
    value_ = other.value_;
    text_ = std::move(other.text_);
    if (value_.kind == DWE_UI_V_STR) {
      value_.v.s = {.data = text_.data(), .len = static_cast<std::uint32_t>(text_.size())};
    }
    return *this;
  }
  ~OwnedValue() = default;

  [[nodiscard]] const dwe_ui_value& get() const { return value_; }
  [[nodiscard]] std::uint8_t kind() const { return value_.kind; }

  [[nodiscard]] friend bool operator==(const OwnedValue& left, const OwnedValue& right) {
    if (left.value_.kind != right.value_.kind) {
      return false;
    }
    switch (left.value_.kind) {
    case DWE_UI_V_NONE:
      return true;
    case DWE_UI_V_F64:
      return left.value_.v.d == right.value_.v.d;
    case DWE_UI_V_STR:
      return left.text_ == right.text_;
    default:
      return left.value_.v.u == right.value_.v.u;
    }
  }

private:
  dwe_ui_value value_ = noValue();
  std::string text_;
};

// The id sets of an entry; nullptr when it has none.
[[nodiscard]] inline const dwe_ui_entry_sets* entrySetsOf(const dwe_ui_contract& contract,
                                                          std::uint16_t entry) {
  if (contract.size < offsetof(dwe_ui_contract, entry_sets) + sizeof(contract.entry_sets) ||
      contract.entry_sets == nullptr) {
    return nullptr;
  }
  const std::span rows{contract.entry_sets, contract.entry_sets_count};
  const auto found = std::ranges::lower_bound(rows, entry, {}, &dwe_ui_entry_sets::entry);
  return found != rows.end() && found->entry == entry ? &*found : nullptr;
}

// The id set of an entry's enum value; nullptr when it is no enum.
[[nodiscard]] inline const dwe_ui_id_set* valueSetOf(const dwe_ui_contract& contract,
                                                     std::uint16_t entry) {
  const dwe_ui_entry_sets* sets = entrySetsOf(contract, entry);
  return sets != nullptr && sets->value_set != 0 ? &contract.id_sets[sets->value_set - 1] : nullptr;
}

// A value of a kind as the STR or F64 it stands for, for a backend that takes typed values where it
// wants the text or the number; `set` is an enum's (valueSetOf). The text is the host's.
[[nodiscard]] inline dwe_ui_value plainValue(const dwe_ui_host& host, const dwe_ui_id_set* set,
                                             const dwe_ui_value& value) {
  switch (value.kind) {
  case DWE_UI_V_INT:
    return numberValue(value.v.i);
  case DWE_UI_V_FIXED:
    return numberValue(value.v.i / 65536.0);
  case DWE_UI_V_ENUM:
    return set != nullptr && value.v.u < set->count ? textValue(set->values[value.v.u]) : noValue();
  case DWE_UI_V_TEXTKEY:
  case DWE_UI_V_ASSET: {
    if (value.v.u == 0) {
      return textValue("");
    }
    if (host.game == nullptr ||
        host.game->size < offsetof(dwe_ui_host_contract, id_text) + sizeof(host.game->id_text) ||
        host.game->id_text == nullptr) {
      return noValue();
    }
    std::uint32_t length = 0;
    const char* text = host.game->id_text(host.user, value.kind, value.v.u, &length);
    return text != nullptr ? textValue({text, length}) : noValue();
  }
  default:
    return value;
  }
}

// Writes a message into a caller's error buffer, cut to fit, always ended.
inline void writeError(std::string_view message, char* out, std::uint32_t capacity) {
  if (out == nullptr || capacity == 0) {
    return;
  }
  const std::size_t length = message.size() < capacity ? message.size() : capacity - 1U;
  std::memcpy(out, message.data(), length);
  out[length] = '\0';
}

// Why a backend may not run on a host: the ABI's major, the caps it requires, the contract's hash;
// empty when it may.
[[nodiscard]] inline std::string refusal(const dwe_ui_backend_info& info, const dwe_ui_host& host) {
  if ((info.abi >> 16U) != (host.abi >> 16U)) {
    return "the backend's ABI major differs from the host's";
  }
  if ((info.requires_caps & ~host.caps) != 0U) {
    return "the host lacks capabilities the backend requires";
  }
  if (info.contract_hash != 0U &&
      (host.contract == nullptr || host.contract->hash != info.contract_hash)) {
    return "the backend was built for another contract";
  }
  return {};
}

// The table of an extension by its name (ABI 1.1); none from a backend built before extensions or
// without one of that name.
[[nodiscard]] inline const void* extensionOf(const dwe_ui_backend_api& api, std::string_view name) {
  if (api.size < offsetof(dwe_ui_backend_api, extension) + sizeof(api.extension) ||
      api.extension == nullptr) {
    return nullptr;
  }
  return api.extension(name.data(), static_cast<std::uint32_t>(name.size()));
}

// A backend made on a host through its entry point, destroyed with this object.
class Instance {
public:
  Instance(const Instance&) = delete;
  Instance& operator=(const Instance&) = delete;
  Instance(Instance&& other) noexcept
      : api_{std::exchange(other.api_, nullptr)}, backend_{std::exchange(other.backend_, nullptr)} {
  }
  Instance& operator=(Instance&& other) noexcept {
    if (this != &other) {
      reset();
      api_ = std::exchange(other.api_, nullptr);
      backend_ = std::exchange(other.backend_, nullptr);
    }
    return *this;
  }
  ~Instance() { reset(); }

  // Asks the entry for its table and checks it against the host.
  [[nodiscard]] static std::expected<const dwe_ui_backend_api*, std::string>
  table(dwe_ui_backend_entry_fn entry, const dwe_ui_host& host) {
    std::array<char, ErrorBytes> error{};
    const dwe_ui_backend_api* api = nullptr;
    if (entry(Abi, &host, &api, error.data(), ErrorBytes) != 0 || api == nullptr) {
      return std::unexpected{std::string{error.data()}};
    }
    if (std::string why = refusal(api->info, host); !why.empty()) {
      return std::unexpected{std::move(why)};
    }
    if (api->frame == nullptr || api->screens == nullptr) {
      return std::unexpected{std::string{"the backend's table has no frame or screen calls"}};
    }
    return api;
  }

  // Asks the entry for its table, checks it against the host and creates the backend.
  [[nodiscard]] static std::expected<Instance, std::string>
  create(dwe_ui_backend_entry_fn entry, const dwe_ui_host& host, const dwe_ui_create& config) {
    auto api = table(entry, host);
    if (!api) {
      return std::unexpected{std::move(api.error())};
    }
    return create(**api, host, config);
  }

  // Creates the backend of a table already checked (table).
  [[nodiscard]] static std::expected<Instance, std::string>
  create(const dwe_ui_backend_api& checked, const dwe_ui_host& host, const dwe_ui_create& config) {
    std::array<char, ErrorBytes> error{};
    const dwe_ui_backend_api* api = &checked;
    dwe_ui_backend* backend = nullptr;
    if (api->create(&host, &config, &backend, error.data(), ErrorBytes) == 0 ||
        backend == nullptr) {
      return std::unexpected{std::string{error.data()}};
    }
    return Instance{api, backend};
  }

  [[nodiscard]] const dwe_ui_backend_api& api() const { return *api_; }
  [[nodiscard]] const dwe_ui_frame_api& frame() const { return *api_->frame; }
  [[nodiscard]] const dwe_ui_screen_api& screens() const { return *api_->screens; }
  [[nodiscard]] dwe_ui_backend* get() const { return backend_; }

private:
  static constexpr std::uint32_t ErrorBytes = 256;

  Instance(const dwe_ui_backend_api* api, dwe_ui_backend* backend) : api_{api}, backend_{backend} {}

  void reset() {
    if (backend_ != nullptr) {
      api_->destroy(backend_);
      backend_ = nullptr;
    }
  }

  const dwe_ui_backend_api* api_ = nullptr;
  dwe_ui_backend* backend_ = nullptr;
};

} // namespace dwe::ui_backend
