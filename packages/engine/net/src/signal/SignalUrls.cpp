#include <NetSignal.hpp>

#include <algorithm>

namespace dwe::net {

namespace {

std::string withoutTrailingSlash(std::string_view server) {
  while (server.ends_with('/')) {
    server.remove_suffix(1);
  }
  return std::string{server};
}

std::string base(std::string_view server) {
  return withoutTrailingSlash(server) + "/" + std::string{SignalProtocol};
}

// A room of more than two seats says so; two seats is the first protocol's room, without it.
std::string seatsQuery(int seats, bool first) {
  if (seats <= 2) {
    return {};
  }
  return std::string{first ? "?" : "&"} + "seats=" + std::to_string(std::min(seats, MaxRoomSeats));
}

} // namespace

std::string percentEncoded(std::string_view text) {
  constexpr std::string_view Hex = "0123456789ABCDEF";
  std::string out;
  for (const char letter : text) {
    const auto byte = static_cast<unsigned char>(letter);
    const bool unreserved = (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') ||
                            (byte >= '0' && byte <= '9') || byte == '-' || byte == '_' ||
                            byte == '.' || byte == '~';
    if (unreserved) {
      out.push_back(letter);
    } else {
      out.push_back('%');
      out.push_back(Hex.at(byte >> 4U));
      out.push_back(Hex.at(byte & 0x0FU));
    }
  }
  return out;
}

std::string hostUrl(std::string_view server, bool listed, int seats) {
  return base(server) + "/host" + (listed ? "?public=1" : "") + seatsQuery(seats, !listed);
}

std::string seatUrl(std::string_view server, std::string_view code, std::string_view token,
                    int taken) {
  return base(server) + "/host/" + std::string{code} + "?token=" + percentEncoded(token) +
         "&taken=" + std::to_string(std::max(taken, 0));
}

std::string hostUrl(std::string_view server, const PublicHost& listing, int seats) {
  std::string url = base(server) + "/host?public=1" + seatsQuery(seats, false);
  const std::string name = directoryName(listing.name);
  if (!name.empty()) {
    url += "&name=" + percentEncoded(name);
  }
  if (!listing.icon.empty()) {
    url += "&icon=" + percentEncoded(listing.icon);
  }
  if (!listing.compat.empty()) {
    url += "&compat=" + percentEncoded(listing.compat);
  }
  if (!listing.mode.empty()) {
    url += "&mode=" + percentEncoded(listing.mode);
  }
  return url;
}

std::string roomsUrl(std::string_view server, std::string_view compat) {
  return base(server) + "/rooms" +
         (compat.empty() ? std::string{} : "?compat=" + percentEncoded(compat));
}

std::string infoUrl(std::string_view server) {
  return base(server) + "/info";
}

std::string stateUrl(std::string_view server, std::string_view code, std::string_view token,
                     std::string_view state) {
  return base(server) + "/rooms/" + percentEncoded(code) + "/state?token=" + percentEncoded(token) +
         "&state=" + percentEncoded(state);
}

std::vector<std::string> relayUrls(std::span<const IceServer> servers) {
  std::vector<std::string> urls;
  for (const IceServer& server : servers) {
    if (server.username.empty() || server.credential.empty()) {
      continue;
    }
    for (const std::string& url : server.urls) {
      // turn:host[:port][?transport=udp]; turns: and TCP go through TLS or TCP, which libjuice
      // does not relay over.
      if (!url.starts_with("turn:") || url.contains("transport=tcp") ||
          url.contains("transport=tls") || url.contains('@')) {
        continue;
      }
      urls.push_back("turn:" + percentEncoded(server.username) + ":" +
                     percentEncoded(server.credential) + "@" + url.substr(5));
    }
  }
  return urls;
}

std::string joinUrl(std::string_view server, std::string_view code) {
  return withoutTrailingSlash(server) + "/" + std::string{SignalProtocol} + "/join/" +
         std::string{code};
}

} // namespace dwe::net
