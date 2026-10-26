#include <string>
#include <vector>

#include "KOReaderPendingProgress.h"
#include "doctest/doctest.h"

namespace {
KOReaderPendingProgress rec(const std::string& document, const std::string& xpath, float pct = 0.5f) {
  KOReaderPendingProgress r;
  r.document = document;
  r.xpath = xpath;
  r.percentage = pct;
  return r;
}
}  // namespace

TEST_CASE("pending KOSync progress keeps the newest position per book") {
  std::vector<KOReaderPendingProgress> records;
  kosync_pending::upsert(records, rec("a", "/body/p[1]", 0.1f));
  kosync_pending::upsert(records, rec("b", "/body/p[2]"));
  kosync_pending::upsert(records, rec("a", "/body/p[9]", 0.9f));

  REQUIRE(records.size() == 2);
  CHECK(records[0].document == "b");
  CHECK(records[1].document == "a");
  CHECK(records[1].xpath == "/body/p[9]");
  CHECK(records[1].percentage == doctest::Approx(0.9f));
}

TEST_CASE("pending KOSync progress drops the oldest book past the cap") {
  std::vector<KOReaderPendingProgress> records;
  for (size_t i = 0; i <= kosync_pending::kMaxRecords; ++i) {
    kosync_pending::upsert(records, rec("doc" + std::to_string(i), "/x"));
  }
  REQUIRE(records.size() == kosync_pending::kMaxRecords);
  CHECK(records.front().document == "doc1");
  CHECK(records.back().document == "doc" + std::to_string(kosync_pending::kMaxRecords));
}

TEST_CASE("a push removes its record but not a newer close of the same book") {
  std::vector<KOReaderPendingProgress> records;
  kosync_pending::upsert(records, rec("a", "/old"));
  const KOReaderPendingProgress inFlight = records.front();
  // The book was reopened and closed further on while the push was in flight.
  kosync_pending::upsert(records, rec("a", "/new"));

  kosync_pending::removePushed(records, inFlight);
  REQUIRE(records.size() == 1);
  CHECK(records.front().xpath == "/new");

  kosync_pending::removePushed(records, rec("a", "/new"));
  CHECK(records.empty());
}

TEST_CASE("push outcomes: auth/network/heap stop the session, 4xx drops, 5xx retries later") {
  using kosync_pending::classifyPush;
  using kosync_pending::PushOutcome;
  CHECK(classifyPush(KOReaderSyncClient::OK, 200) == PushOutcome::Pushed);
  CHECK(classifyPush(KOReaderSyncClient::SERVER_ERROR, 404) == PushOutcome::Rejected);
  CHECK(classifyPush(KOReaderSyncClient::SERVER_ERROR, 422) == PushOutcome::Rejected);
  CHECK(classifyPush(KOReaderSyncClient::SERVER_ERROR, 503) == PushOutcome::KeepTryNext);
  CHECK(classifyPush(KOReaderSyncClient::SERVER_ERROR, 0) == PushOutcome::KeepTryNext);
  CHECK(classifyPush(KOReaderSyncClient::AUTH_FAILED, 401) == PushOutcome::KeepStop);
  CHECK(classifyPush(KOReaderSyncClient::NETWORK_ERROR, 0) == PushOutcome::KeepStop);
  CHECK(classifyPush(KOReaderSyncClient::LOW_MEMORY, 0) == PushOutcome::KeepStop);
  CHECK(classifyPush(KOReaderSyncClient::NO_CREDENTIALS, 0) == PushOutcome::KeepStop);
}

TEST_CASE("a failed push waits a minute before the next attempt") {
  CHECK(kosync_pending::attemptDue(false, 5, 0));
  CHECK_FALSE(kosync_pending::attemptDue(true, 1000 + kosync_pending::kRetryGapMs - 1, 1000));
  CHECK(kosync_pending::attemptDue(true, 1000 + kosync_pending::kRetryGapMs, 1000));
  // millis() wrap: unsigned subtraction still measures elapsed time.
  CHECK(kosync_pending::attemptDue(true, 10, static_cast<unsigned long>(-1) - kosync_pending::kRetryGapMs));
}
