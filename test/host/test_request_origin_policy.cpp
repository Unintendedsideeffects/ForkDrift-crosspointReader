#include "doctest/doctest.h"
#include "network/server/RequestOriginPolicy.h"

TEST_CASE("request origin policy evaluates Host and Origin headers") {
  using network::evaluateRequestOrigin;
  using network::OriginVerdict;

  // 16-row policy table from Plan 126 Step 1
  CHECK(evaluateRequestOrigin("192.168.1.50", "") == OriginVerdict::Allow);
  CHECK(evaluateRequestOrigin("192.168.1.50", "http://192.168.1.50") == OriginVerdict::Allow);
  CHECK(evaluateRequestOrigin("192.168.1.50:80", "http://192.168.1.50") == OriginVerdict::Allow);
  CHECK(evaluateRequestOrigin("crosspoint.local", "http://crosspoint.local") == OriginVerdict::Allow);
  CHECK(evaluateRequestOrigin("CrossPoint.LOCAL", "http://crosspoint.local") == OriginVerdict::Allow);
  CHECK(evaluateRequestOrigin("192.168.4.1", "http://192.168.4.1") == OriginVerdict::Allow);
  CHECK(evaluateRequestOrigin("", "") == OriginVerdict::Allow);

  CHECK(evaluateRequestOrigin("192.168.1.50", "https://evil.example") == OriginVerdict::CrossSite);
  CHECK(evaluateRequestOrigin("192.168.1.50", "null") == OriginVerdict::CrossSite);
  CHECK(evaluateRequestOrigin("192.168.1.50", "http://192.168.1.51") == OriginVerdict::CrossSite);
  CHECK(evaluateRequestOrigin("crosspoint.local", "http://crosspoint.local.evil.example") == OriginVerdict::CrossSite);

  CHECK(evaluateRequestOrigin("evil.example", "") == OriginVerdict::ForeignHost);
  CHECK(evaluateRequestOrigin("evil.example", "http://evil.example") == OriginVerdict::ForeignHost);
  CHECK(evaluateRequestOrigin("192.168.1.50.evil.example", "") == OriginVerdict::ForeignHost);
  CHECK(evaluateRequestOrigin("999.1.1.1", "") == OriginVerdict::ForeignHost);
  CHECK(evaluateRequestOrigin("1.2.3", "") == OriginVerdict::ForeignHost);
}
