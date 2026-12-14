#include "UpdateChecker.h"

#include <QTest>

class TestUpdateChecker : public QObject {
  Q_OBJECT

private Q_SLOTS:
  void testVersionComparison() {
    QVERIFY(UpdateChecker::isNewerVersion(QStringLiteral("0.1.4"), QStringLiteral("v0.1.5")));
    QVERIFY(UpdateChecker::isNewerVersion(QStringLiteral("0.1.4"), QStringLiteral("0.1.10")));
    QVERIFY(UpdateChecker::isNewerVersion(QStringLiteral("0.1.9"), QStringLiteral("v0.2.0")));
    QVERIFY(UpdateChecker::isNewerVersion(QStringLiteral("0.9.9"), QStringLiteral("1.0.0")));

    QVERIFY(!UpdateChecker::isNewerVersion(QStringLiteral("0.1.4"), QStringLiteral("v0.1.4")));
    QVERIFY(!UpdateChecker::isNewerVersion(QStringLiteral("0.1.5"), QStringLiteral("v0.1.4")));
    QVERIFY(!UpdateChecker::isNewerVersion(QStringLiteral("0.1.4"), QString()));
    QVERIFY(!UpdateChecker::isNewerVersion(QStringLiteral("0.1.4"), QStringLiteral("not-a-version")));
  }

  void testParseReleasePayload() {
    const QByteArray validJson = QByteArrayLiteral(
      "{\"tag_name\":\"v0.1.5\",\"html_url\":\"https://github.com/jacostag/KDropShelf/releases/tag/v0.1.5\"}"
    );
    const UpdateChecker::ParsedRelease parsed = UpdateChecker::parseReleasePayload(validJson);
    QVERIFY(parsed.valid);
    QCOMPARE(parsed.version, QStringLiteral("0.1.5"));
    QCOMPARE(parsed.htmlUrl, QStringLiteral("https://github.com/jacostag/KDropShelf/releases/tag/v0.1.5"));

    // Untrusted html_url falls back to canonical releases/latest page
    const QByteArray untrustedUrlJson = QByteArrayLiteral(
      "{\"tag_name\":\"v0.2.0\",\"html_url\":\"https://evil.example/phish\"}"
    );
    const UpdateChecker::ParsedRelease safe = UpdateChecker::parseReleasePayload(untrustedUrlJson);
    QVERIFY(safe.valid);
    QCOMPARE(safe.version, QStringLiteral("0.2.0"));
    QCOMPARE(safe.htmlUrl, QStringLiteral("https://github.com/jacostag/KDropShelf/releases/latest"));

    // Invalid JSON fails cleanly
    QVERIFY(!UpdateChecker::parseReleasePayload(QByteArrayLiteral("not json")).valid);
  }

  void testAutoDismissBehavior() {
    UpdateChecker checker(QStringLiteral("0.1.4"));
    checker.setDismissDelayMs(40);

    // 1. Up-to-date message auto-dismisses
    checker.applyReleasePayload(QByteArrayLiteral(
      "{\"tag_name\":\"v0.1.4\",\"html_url\":\"https://github.com/jacostag/KDropShelf/releases/tag/v0.1.4\"}"
    ));
    QVERIFY(!checker.updateAvailable());
    QCOMPARE(checker.statusKind(), QStringLiteral("positive"));
    QVERIFY(!checker.statusMessage().isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(checker.statusMessage().isEmpty(), 2000);

    // 2. Error message auto-dismisses
    checker.applyError(QStringLiteral("Host not found"));
    QCOMPARE(checker.statusKind(), QStringLiteral("error"));
    QVERIFY(checker.statusMessage().contains(QStringLiteral("Host not found")));
    QTRY_VERIFY_WITH_TIMEOUT(checker.statusMessage().isEmpty(), 2000);

    // 3. Update-available banner and release button stay visible (do NOT auto-dismiss)
    checker.applyReleasePayload(QByteArrayLiteral(
      "{\"tag_name\":\"v0.2.0\",\"html_url\":\"https://github.com/jacostag/KDropShelf/releases/tag/v0.2.0\"}"
    ));
    QVERIFY(checker.updateAvailable());
    QCOMPARE(checker.latestVersion(), QStringLiteral("0.2.0"));
    QCOMPARE(checker.latestReleaseUrl(), QStringLiteral("https://github.com/jacostag/KDropShelf/releases/tag/v0.2.0"));
    QCOMPARE(checker.statusKind(), QStringLiteral("info"));
    QVERIFY(checker.statusMessage().contains(QStringLiteral("v0.2.0")));

    QTest::qWait(120);
    QVERIFY(checker.updateAvailable());
    QVERIFY(!checker.statusMessage().isEmpty());

    // Manual dismiss hides banner while preserving the release button
    checker.dismissStatus();
    QVERIFY(checker.statusMessage().isEmpty());
    QVERIFY(checker.updateAvailable());

    // Reset (when Settings closes) clears all state
    checker.reset();
    QVERIFY(!checker.updateAvailable());
    QVERIFY(checker.latestVersion().isEmpty());
  }
};

QTEST_MAIN(TestUpdateChecker)
#include "test_update_checker.moc"
