#include "ResponseCacheControl.h"

#include <CesiumAsync/HttpHeaders.h>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstddef>
#include <optional>
#include <string_view>
#include <system_error>

namespace CesiumAsync {
namespace {
std::string_view trimSpace(std::string_view str) noexcept {
  const size_t begin = str.find_first_not_of(" \t");
  if (begin == std::string_view::npos) {
    return {};
  }
  const size_t end = str.find_last_not_of(" \t");
  return str.substr(begin, end - begin + 1);
}

bool equalsIgnoreCase(std::string_view a, std::string_view b) noexcept {
  return a.size() == b.size() &&
         std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
           return std::tolower(static_cast<unsigned char>(x)) ==
                  std::tolower(static_cast<unsigned char>(y));
         });
}

// Parses a delta-seconds directive value. Malformed values are ignored rather
// than failing the request.
std::optional<int> parseSeconds(std::string_view value) noexcept {
  value = trimSpace(value);
  if (value.size() >= 2 && value.front() == '"' && value.back() == '"') {
    value = value.substr(1, value.size() - 2);
  }
  int result = 0;
  const auto [ptr, ec] =
      std::from_chars(value.data(), value.data() + value.size(), result);
  if (ec != std::errc() || ptr != value.data() + value.size()) {
    return std::nullopt;
  }
  return result;
}
} // namespace

ResponseCacheControl::ResponseCacheControl(
    bool mustRevalidate,
    bool noCache,
    bool noStore,
    bool noTransform,
    bool accessControlPublic,
    bool accessControlPrivate,
    bool proxyRevalidate,
    std::optional<int> maxAge,
    std::optional<int> sharedMaxAge,
    std::optional<int> staleWhileRevalidate)
    : _mustRevalidate{mustRevalidate},
      _noCache{noCache},
      _noStore{noStore},
      _noTransform{noTransform},
      _accessControlPublic{accessControlPublic},
      _accessControlPrivate{accessControlPrivate},
      _proxyRevalidate{proxyRevalidate},
      _maxAge{maxAge},
      _sharedMaxAge{sharedMaxAge},
      _staleWhileRevalidate{staleWhileRevalidate} {}

/*static*/ std::optional<ResponseCacheControl>
ResponseCacheControl::parseFromResponseHeaders(const HttpHeaders& headers) {
  const auto cacheControlIter = headers.find("Cache-Control");
  if (cacheControlIter == headers.end()) {
    return std::nullopt;
  }

  bool mustRevalidate = false;
  bool noCache = false;
  bool noStore = false;
  bool noTransform = false;
  bool accessControlPublic = false;
  bool accessControlPrivate = false;
  bool proxyRevalidate = false;
  std::optional<int> maxAge;
  std::optional<int> sharedMaxAge;
  std::optional<int> staleWhileRevalidate;

  std::string_view remaining = cacheControlIter->second;
  while (!remaining.empty()) {
    const size_t comma = remaining.find(',');
    const std::string_view directive = trimSpace(remaining.substr(0, comma));
    remaining = comma == std::string_view::npos ? std::string_view()
                                                : remaining.substr(comma + 1);

    const size_t equals = directive.find('=');
    if (equals == std::string_view::npos) {
      if (equalsIgnoreCase(directive, "must-revalidate")) {
        mustRevalidate = true;
      } else if (equalsIgnoreCase(directive, "no-cache")) {
        noCache = true;
      } else if (equalsIgnoreCase(directive, "no-store")) {
        noStore = true;
      } else if (equalsIgnoreCase(directive, "no-transform")) {
        noTransform = true;
      } else if (equalsIgnoreCase(directive, "public")) {
        accessControlPublic = true;
      } else if (equalsIgnoreCase(directive, "private")) {
        accessControlPrivate = true;
      } else if (equalsIgnoreCase(directive, "proxy-revalidate")) {
        proxyRevalidate = true;
      }
      continue;
    }

    // The first occurrence of a parameterized directive wins.
    const std::string_view name = trimSpace(directive.substr(0, equals));
    const std::string_view value = directive.substr(equals + 1);
    if (!maxAge && equalsIgnoreCase(name, "max-age")) {
      maxAge = parseSeconds(value);
    } else if (!sharedMaxAge && equalsIgnoreCase(name, "s-maxage")) {
      sharedMaxAge = parseSeconds(value);
    } else if (
        !staleWhileRevalidate &&
        equalsIgnoreCase(name, "stale-while-revalidate")) {
      staleWhileRevalidate = parseSeconds(value);
    }
  }

  return ResponseCacheControl(
      mustRevalidate,
      noCache,
      noStore,
      noTransform,
      accessControlPublic,
      accessControlPrivate,
      proxyRevalidate,
      maxAge,
      sharedMaxAge,
      staleWhileRevalidate);
}
} // namespace CesiumAsync
