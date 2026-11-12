#pragma once

#include <string>

namespace network {

// Whether the device should serve a request, judged only from the Host and
// Origin headers a browser attaches. Non-browser clients send no Origin and a
// literal-IP or .local Host, and pass.
enum class OriginVerdict { Allow, ForeignHost, CrossSite };

// host:   the request's Host header (may include :port); empty if absent.
// origin: the request's Origin header; empty if absent.
OriginVerdict evaluateRequestOrigin(const std::string& host, const std::string& origin);

}  // namespace network
