#include "application/window_startup_tracker.h"
#include "domain/ports/window_manager_backend.h"
#include "domain/window_identity.h"

#include <QLatin1String>
#include <QPair>
#include <QtTest>
#include <memory>
#include <utility>

namespace {

constexpr QLatin1String kApp{"org.kde.kate"};
constexpr QLatin1String kMissingApp{"org.kde.missing"};

WindowSelector selectorFor(const QString& app, const QString& role, const QString& title) {
    WindowSelector selector;
    selector.desktopFileName = app;
    selector.windowRole = role;
    selector.resourceClass = app;
    selector.normalizedTitle = normalizeTitle(title);
    selector.titleKey = titleKeyFor(selector.normalizedTitle);
    return selector;
}

WindowInfo windowFor(const QString& id, const QString& app, const QString& role,
                     const QString& title) {
    WindowInfo window;
    window.id = id;
    window.desktopFileName = app;
    window.windowRole = role;
    window.resourceClass = app;
    window.title = title;
    return window;
}

class FakeBackend final : public WindowManagerBackend {
  public:
    [[nodiscard]] QString backendId() const override {
        return QStringLiteral("fake");
    }
    [[nodiscard]] QSet<Capability> capabilities() const override {
        return {Capability::EnumerateWindows};
    }
    void listWindows(std::function<void(BackendResult)> callback) override {
        m_listCallbacks.append(std::move(callback));
    }
    void captureLayout(std::function<void(BackendResult)> callback) override {
        callback({CapabilityStatus::Supported, {}, {}});
    }
    void restoreLayout(const WindowLayout&, std::function<void(BackendResult)> callback) override {
        callback({CapabilityStatus::Supported, {}, {}});
    }
    void subscribeWindowEvents(std::function<void(WindowInfo, bool)> callback) override {
        m_eventCallback = std::move(callback);
    }

    void deliverList(const QList<WindowInfo>& windows) {
        QList<std::function<void(BackendResult)>> pending;
        pending.swap(m_listCallbacks);
        for (const auto& callback : pending) {
            callback({CapabilityStatus::Supported, {}, windows});
        }
    }
    void emitAdded(const WindowInfo& window) {
        if (m_eventCallback) {
            ++m_eventCallbackCalls;
            m_eventCallback(window, true);
        }
    }
    void emitRemoved(const QString& id) {
        if (m_eventCallback) {
            ++m_eventCallbackCalls;
            WindowInfo window;
            window.id = id;
            m_eventCallback(window, false);
        }
    }
    [[nodiscard]] int pendingListCalls() const {
        return m_listCallbacks.size();
    }
    [[nodiscard]] int eventCallbackCalls() const {
        return m_eventCallbackCalls;
    }

  private:
    int m_eventCallbackCalls = 0;
    QList<std::function<void(BackendResult)>> m_listCallbacks;
    std::function<void(WindowInfo, bool)> m_eventCallback;
};

struct Observer final {
    int finishCount = 0;
    bool success = false;
    QString message;
    QList<WindowMatch> matches;
    QList<QPair<int, int>> progress;

    explicit Observer(WindowStartupTracker* tracker) {
        QObject::connect(
            tracker, &WindowStartupTracker::finished, tracker,
            [this](bool ok, const QString& message, const QList<WindowMatch>& matches) {
                ++finishCount;
                success = ok;
                this->message = message;
                this->matches = matches;
            });
        QObject::connect(tracker, &WindowStartupTracker::progress, tracker,
                         [this](int matched, int total) { progress.append({matched, total}); });
    }
};

} // namespace

class WindowStartupTrackerTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void immediateExistingWindowFinishes();
    void delayedWindowArrivesViaEvent();
    void eventBeforeListSnapshotIsKept();
    void removalBeforeListSnapshotIsHonoured();
    void timeoutReportsMissingSelector();
    void cancelIgnoresLateCallbacks();
    void destroyedTrackerIgnoresWindowEvents();
    void progressIsMonotonic();
    void allOrNothingWhenSelectorMissing();
    void resourceClassFallbackMatchesLateWindowWithoutDesktopFileName();
    void resourceClassFallbackAmbiguityRemainsFailClosed();
    void desktopFileNameConflictDoesNotResolveSelector();
};

void WindowStartupTrackerTest::immediateExistingWindowFinishes() {
    FakeBackend backend;
    WindowStartupTracker tracker(&backend);
    Observer observer(&tracker);

    const WindowSelector selector =
        selectorFor(kApp, QStringLiteral("main"), QStringLiteral("Untitled — Kate"));
    tracker.start({selector}, 1000);
    QCOMPARE(backend.pendingListCalls(), 1);
    backend.deliverList({windowFor(QStringLiteral("w-1"), kApp, QStringLiteral("main"),
                                   QStringLiteral("Untitled — Kate"))});

    QCOMPARE(observer.finishCount, 1);
    QVERIFY(observer.success);
    QCOMPARE(observer.matches.size(), 1);
    QCOMPARE(observer.matches.first().confidence, MatchConfidence::High);
    QCOMPARE(observer.matches.first().matchedWindowId, QStringLiteral("w-1"));
    QCOMPARE(observer.progress.size(), 1);
    QCOMPARE(observer.progress.first(), qMakePair(1, 1));
}

void WindowStartupTrackerTest::delayedWindowArrivesViaEvent() {
    FakeBackend backend;
    WindowStartupTracker tracker(&backend);
    Observer observer(&tracker);

    const WindowSelector selector =
        selectorFor(kApp, QStringLiteral("main"), QStringLiteral("Untitled — Kate"));
    tracker.start({selector}, 1000);
    backend.deliverList({});
    QCOMPARE(observer.finishCount, 0);

    backend.emitAdded(windowFor(QStringLiteral("w-late"), kApp, QStringLiteral("main"),
                                QStringLiteral("Untitled — Kate")));
    QCOMPARE(observer.finishCount, 1);
    QVERIFY(observer.success);
    QCOMPARE(observer.matches.first().matchedWindowId, QStringLiteral("w-late"));

    // O tracker já terminou: um evento posterior não pode emitir outro resultado.
    backend.emitAdded(windowFor(QStringLiteral("w-late"), kApp, QStringLiteral("main"),
                                QStringLiteral("Untitled — Kate")));
    QCOMPARE(observer.finishCount, 1);
}

void WindowStartupTrackerTest::eventBeforeListSnapshotIsKept() {
    FakeBackend backend;
    WindowStartupTracker tracker(&backend);
    Observer observer(&tracker);

    const WindowSelector selector =
        selectorFor(kApp, QStringLiteral("main"), QStringLiteral("Untitled — Kate"));
    tracker.start({selector}, 500);

    // O evento chega antes da resposta de listWindows, que ainda não conhece a janela.
    backend.emitAdded(windowFor(QStringLiteral("w-early"), kApp, QStringLiteral("main"),
                                QStringLiteral("Untitled — Kate")));
    backend.deliverList({});

    QCOMPARE(observer.finishCount, 1);
    QVERIFY(observer.success);
    QCOMPARE(observer.matches.first().matchedWindowId, QStringLiteral("w-early"));
}

void WindowStartupTrackerTest::removalBeforeListSnapshotIsHonoured() {
    FakeBackend backend;
    WindowStartupTracker tracker(&backend);
    Observer observer(&tracker);

    const WindowSelector selector =
        selectorFor(kApp, QStringLiteral("main"), QStringLiteral("Untitled — Kate"));
    tracker.start({selector}, 500);
    backend.emitRemoved(QStringLiteral("w-stale"));
    backend.deliverList({windowFor(QStringLiteral("w-stale"), kApp, QStringLiteral("main"),
                                   QStringLiteral("Untitled — Kate"))});

    QCOMPARE(observer.finishCount, 0);
    QVERIFY(!observer.success);
    QCOMPARE(observer.progress.size(), 1);
    QCOMPARE(observer.progress.first(), qMakePair(0, 1));
    tracker.cancel();
}

void WindowStartupTrackerTest::timeoutReportsMissingSelector() {
    FakeBackend backend;
    WindowStartupTracker tracker(&backend);
    Observer observer(&tracker);

    WindowSelector selector =
        selectorFor(kMissingApp, QStringLiteral("ghost"), QStringLiteral("Never Opened"));
    selector.legacyWindowId = QStringLiteral("0x-missing");
    tracker.start({selector}, 30);
    backend.deliverList({});

    QTRY_VERIFY_WITH_TIMEOUT(observer.finishCount == 1, 1000);
    QVERIFY(!observer.success);
    QVERIFY2(observer.message.contains(QStringLiteral("never opened")),
             qPrintable(observer.message));
    QVERIFY2(observer.message.contains(kMissingApp), qPrintable(observer.message));
    QVERIFY(!observer.message.contains(QStringLiteral("0x-missing")));
    QCOMPARE(observer.matches.size(), 1);
    QCOMPARE(observer.matches.first().confidence, MatchConfidence::None);
    QVERIFY(!observer.matches.first().reason.isEmpty());
}

void WindowStartupTrackerTest::cancelIgnoresLateCallbacks() {
    FakeBackend backend;
    WindowStartupTracker tracker(&backend);
    Observer observer(&tracker);

    const WindowSelector first =
        selectorFor(kApp, QStringLiteral("main"), QStringLiteral("Untitled — Kate"));
    tracker.start({first}, 40);
    QCOMPARE(backend.pendingListCalls(), 1);
    tracker.cancel();
    QCOMPARE(observer.finishCount, 1);
    QVERIFY(!observer.success);
    QVERIFY(observer.message.contains(QStringLiteral("cancelado")));
    tracker.cancel();
    QCOMPARE(observer.finishCount, 1);

    // Nem o timer, nem um evento, nem a resposta antiga de listWindows podem reviver a espera.
    QTest::qWait(80);
    backend.emitAdded(windowFor(QStringLiteral("w-late"), kApp, QStringLiteral("main"),
                                QStringLiteral("Untitled — Kate")));
    backend.deliverList({windowFor(QStringLiteral("w-late"), kApp, QStringLiteral("main"),
                                   QStringLiteral("Untitled — Kate"))});
    QCOMPARE(observer.finishCount, 1);
    QCOMPARE(observer.progress.size(), 0);

    // Um novo arranque usa uma geração nova e funciona normalmente.
    const WindowSelector second =
        selectorFor(kApp, QStringLiteral("dialog"), QStringLiteral("Save As"));
    tracker.start({second}, 200);
    backend.deliverList({windowFor(QStringLiteral("w-dialog"), kApp, QStringLiteral("dialog"),
                                   QStringLiteral("Save As"))});
    QCOMPARE(observer.finishCount, 2);
    QVERIFY(observer.success);
    QCOMPARE(observer.matches.first().matchedWindowId, QStringLiteral("w-dialog"));
}

void WindowStartupTrackerTest::destroyedTrackerIgnoresWindowEvents() {
    FakeBackend backend;
    auto tracker = std::make_unique<WindowStartupTracker>(&backend);
    int finishCount = 0;
    QObject::connect(
        tracker.get(), &WindowStartupTracker::finished, tracker.get(),
        [&finishCount](bool, const QString&, const QList<WindowMatch>&) { ++finishCount; });

    const WindowSelector selector =
        selectorFor(kApp, QStringLiteral("main"), QStringLiteral("Untitled — Kate"));
    tracker->start({selector}, 500);
    QCOMPARE(backend.pendingListCalls(), 1);
    tracker.reset();

    // O backend ainda tem o callback guardado; invocá-lo após a destruição é um no-op seguro.
    backend.emitAdded(windowFor(QStringLiteral("w-after"), kApp, QStringLiteral("main"),
                                QStringLiteral("Untitled — Kate")));
    backend.deliverList({windowFor(QStringLiteral("w-after"), kApp, QStringLiteral("main"),
                                   QStringLiteral("Untitled — Kate"))});
    QCOMPARE(backend.eventCallbackCalls(), 1);
    QCOMPARE(finishCount, 0);
}

void WindowStartupTrackerTest::progressIsMonotonic() {
    FakeBackend backend;
    WindowStartupTracker tracker(&backend);
    Observer observer(&tracker);

    const QList<WindowSelector> selectors{
        selectorFor(kApp, QStringLiteral("main"), QStringLiteral("One — Kate")),
        selectorFor(kApp, QStringLiteral("dialog"), QStringLiteral("Two — Kate")),
        selectorFor(kApp, QStringLiteral("tool"), QStringLiteral("Three — Kate"))};
    tracker.start(selectors, 1000);
    backend.deliverList({windowFor(QStringLiteral("w-1"), kApp, QStringLiteral("main"),
                                   QStringLiteral("One — Kate"))});
    backend.emitAdded(windowFor(QStringLiteral("w-2"), kApp, QStringLiteral("dialog"),
                                QStringLiteral("Two — Kate")));
    backend.emitAdded(windowFor(QStringLiteral("w-1"), kApp, QStringLiteral("main"),
                                QStringLiteral("One — Kate")));
    backend.emitAdded(windowFor(QStringLiteral("w-3"), kApp, QStringLiteral("tool"),
                                QStringLiteral("Three — Kate")));

    QCOMPARE(observer.progress.size(), 3);
    QCOMPARE(observer.progress.at(0), qMakePair(1, 3));
    QCOMPARE(observer.progress.at(1), qMakePair(2, 3));
    QCOMPARE(observer.progress.at(2), qMakePair(3, 3));
    QCOMPARE(observer.finishCount, 1);
    QVERIFY(observer.success);
    QCOMPARE(observer.matches.size(), 3);
}

void WindowStartupTrackerTest::allOrNothingWhenSelectorMissing() {
    FakeBackend backend;
    WindowStartupTracker tracker(&backend);
    Observer observer(&tracker);

    const QList<WindowSelector> selectors{
        selectorFor(kApp, QStringLiteral("main"), QStringLiteral("One — Kate")),
        selectorFor(kMissingApp, QStringLiteral("ghost"), QStringLiteral("Never Opened"))};
    tracker.start(selectors, 30);
    backend.deliverList({windowFor(QStringLiteral("w-1"), kApp, QStringLiteral("main"),
                                   QStringLiteral("One — Kate"))});

    QCOMPARE(observer.finishCount, 0);
    QCOMPARE(observer.progress.size(), 1);
    QCOMPARE(observer.progress.first(), qMakePair(1, 2));

    QTRY_VERIFY_WITH_TIMEOUT(observer.finishCount == 1, 1000);
    QVERIFY(!observer.success);
    QVERIFY2(observer.message.contains(kMissingApp), qPrintable(observer.message));
    QCOMPARE(observer.matches.size(), 2);
    QCOMPARE(observer.matches.at(0).confidence, MatchConfidence::High);
    QCOMPARE(observer.matches.at(1).confidence, MatchConfidence::None);
    QVERIFY(!observer.matches.at(1).reason.isEmpty());
}

void WindowStartupTrackerTest::resourceClassFallbackMatchesLateWindowWithoutDesktopFileName() {
    FakeBackend backend;
    WindowStartupTracker tracker(&backend);
    Observer observer(&tracker);

    WindowSelector selector;
    selector.resourceClass = QStringLiteral("org.gnome.Calculator");
    selector.windowRole = QStringLiteral("main-window");
    selector.resourceName = QStringLiteral("gnome-calculator");
    tracker.start({selector}, 1000);
    backend.deliverList({});
    QCOMPARE(observer.finishCount, 0);

    WindowInfo late;
    late.id = QStringLiteral("w-late");
    late.resourceClass = QStringLiteral("org.gnome.Calculator");
    late.windowRole = QStringLiteral("main-window");
    late.resourceName = QStringLiteral("gnome-calculator");
    late.title = QStringLiteral("Calculator");
    backend.emitAdded(late);

    QCOMPARE(observer.finishCount, 1);
    QVERIFY(observer.success);
    QCOMPARE(observer.matches.size(), 1);
    QCOMPARE(observer.matches.first().confidence, MatchConfidence::High);
    QCOMPARE(observer.matches.first().matchedWindowId, QStringLiteral("w-late"));
}

void WindowStartupTrackerTest::resourceClassFallbackAmbiguityRemainsFailClosed() {
    FakeBackend backend;
    WindowStartupTracker tracker(&backend);
    Observer observer(&tracker);

    WindowSelector selector;
    selector.resourceClass = QStringLiteral("org.gnome.Calculator");
    selector.windowRole = QStringLiteral("main-window");
    selector.resourceName = QStringLiteral("gnome-calculator");

    WindowInfo w1;
    w1.id = QStringLiteral("w1");
    w1.resourceClass = QStringLiteral("org.gnome.Calculator");
    w1.windowRole = QStringLiteral("main-window");
    w1.resourceName = QStringLiteral("gnome-calculator");
    WindowInfo w2;
    w2.id = QStringLiteral("w2");
    w2.resourceClass = QStringLiteral("org.gnome.Calculator");
    w2.windowRole = QStringLiteral("main-window");
    w2.resourceName = QStringLiteral("gnome-calculator");

    tracker.start({selector}, 30);
    backend.deliverList({w1, w2});

    QTRY_VERIFY_WITH_TIMEOUT(observer.finishCount == 1, 1000);
    QVERIFY(!observer.success);
    QCOMPARE(observer.matches.size(), 1);
    QCOMPARE(observer.matches.first().reason, QStringLiteral("ambiguous"));
}

void WindowStartupTrackerTest::desktopFileNameConflictDoesNotResolveSelector() {
    FakeBackend backend;
    WindowStartupTracker tracker(&backend);
    Observer observer(&tracker);

    WindowSelector selector;
    selector.desktopFileName = QStringLiteral("org.kde.kate");
    selector.resourceClass = QStringLiteral("shared-class");
    selector.windowRole = QStringLiteral("mainwindow");
    selector.resourceName = QStringLiteral("shared-class");
    tracker.start({selector}, 30);

    WindowInfo conflicting;
    conflicting.id = QStringLiteral("w1");
    conflicting.desktopFileName = QStringLiteral("org.gnome.gedit");
    conflicting.resourceClass = QStringLiteral("shared-class");
    conflicting.windowRole = QStringLiteral("mainwindow");
    conflicting.resourceName = QStringLiteral("shared-class");
    backend.deliverList({conflicting});

    QTRY_VERIFY_WITH_TIMEOUT(observer.finishCount == 1, 1000);
    QVERIFY(!observer.success);
    QCOMPARE(observer.matches.size(), 1);
    QVERIFY(observer.matches.first().confidence != MatchConfidence::High);
    QVERIFY(observer.matches.first().confidence != MatchConfidence::Exact);
}

QTEST_GUILESS_MAIN(WindowStartupTrackerTest)

#include "tst_window_startup_tracker.moc"
