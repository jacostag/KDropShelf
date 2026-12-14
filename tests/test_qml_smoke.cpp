#include "ActionEngine.h"
#include "AppSettings.h"
#include "ShelfController.h"
#include "ShelfModel.h"
#include "ThumbnailImageProvider.h"
#include "UpdateChecker.h"

#include <QFile>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QTemporaryDir>
#include <QTest>
#include <memory>

class TestQmlSmoke : public QObject {
  Q_OBJECT

private Q_SLOTS:
  void initTestCase() {
    QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
      QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));
    }
  }

  void testEmbeddedResourcesAvailable() {
    QVERIFY(QFile::exists(QStringLiteral(":/icons/hicolor/scalable/apps/kdropshelf.svg")));
    QVERIFY(QFile::exists(QStringLiteral(":/icons/breeze/status/22/kdropshelf-tray-active.svg")));
    QVERIFY(QFile::exists(QStringLiteral(":/icons/breeze/status/22/kdropshelf-tray-idle.svg")));
    QVERIFY(QFile::exists(QStringLiteral(":/icons/breeze-dark/status/22/kdropshelf-tray-active.svg")));
    QVERIFY(QFile::exists(QStringLiteral(":/icons/breeze-dark/status/22/kdropshelf-tray-idle.svg")));
  }

  void testLoadAllQmlWindows() {
    QTemporaryDir tmpConfig;
    QVERIFY(tmpConfig.isValid());
    qputenv("XDG_CONFIG_HOME", tmpConfig.path().toUtf8());

    AppSettings settings;
    ShelfModel model;
    ActionEngine actions(&model, &settings);
    UpdateChecker updateChecker;
    std::unique_ptr<QQmlApplicationEngine> engine;
    ShelfController controller(&settings, &model);
    controller.setQmlEngineFactory([&engine, &settings, &model, &actions, &updateChecker, &controller]() -> QQmlApplicationEngine * {
      if (!engine) {
        engine = std::make_unique<QQmlApplicationEngine>();
        auto *thumbProvider = new ThumbnailImageProvider(&model);
        engine->addImageProvider(QStringLiteral("shelfthumb"), thumbProvider);
        controller.setThumbnailProvider(thumbProvider);
        engine->rootContext()->setContextProperty(QStringLiteral("appSettings"), &settings);
        engine->rootContext()->setContextProperty(QStringLiteral("shelfModel"), &model);
        engine->rootContext()->setContextProperty(QStringLiteral("actionEngine"), &actions);
        engine->rootContext()->setContextProperty(QStringLiteral("updateChecker"), &updateChecker);
        engine->rootContext()->setContextProperty(QStringLiteral("shelfController"), &controller);
      }
      return engine.get();
    });

    QVERIFY(controller.ensurePrimaryShelfWindow());
    QVERIFY(controller.ensureEdgeWindow());
    QVERIFY(controller.ensureSettingsWindow());
    QTest::qWait(50);
  }
};

QTEST_MAIN(TestQmlSmoke)
#include "test_qml_smoke.moc"
