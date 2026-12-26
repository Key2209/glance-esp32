#include "adapters/windows/MonitorFeed.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QTcpServer>
#include <QTcpSocket>
#include <iostream>

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::cerr << __FILE__ << ':' << __LINE__ << ": " #condition " failed\n"; \
        return 1; \
    } \
} while (false)

template<class Predicate>
bool waitFor(Predicate ready, int timeout = 2000)
{
    QElapsedTimer elapsed;
    elapsed.start();
    while (!ready() && elapsed.elapsed() < timeout) {
        QEventLoop events;
        QTimer::singleShot(10, &events, &QEventLoop::quit);
        events.exec();
    }
    return ready();
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTcpServer server;
    CHECK(server.listen(QHostAddress::LocalHost, 0));
    QByteArray body = R"({"title":"Track","artist":"Singer","current_time_ms":1499,"current_time":9,)"
                      R"("qrc_data":[{"start_time_ms":1000,"duration_ms":500,"content":"first"},)"
                      R"({"start_time_ms":1800,"duration_ms":500,"content":"second"}],)"
                      R"("lyrics":"[00:01]fallback","album_pic_url":"unused"})";
    QByteArray overrideResponse;
    bool stall = false;
    int polls = 0, changes = 0, unexpected = 0;
    QObject::connect(&server, &QTcpServer::newConnection, &app, [&] {
        while (auto *socket = server.nextPendingConnection()) {
            QObject::connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            QObject::connect(socket, &QTcpSocket::readyRead, socket, [&, socket] {
                if (!socket->peek(8192).contains("\r\n\r\n")) return;
                if (!socket->readAll().startsWith("GET /api/current HTTP/1.")) ++unexpected;
                ++polls;
                if (stall) return;
                const auto normal = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\n"
                                    "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body;
                socket->write(overrideResponse.isEmpty() ? normal : overrideResponse);
                socket->disconnectFromHost();
            });
        }
    });
    glance::MonitorFeed feed;
    QObject::connect(&feed, &glance::MonitorFeed::changed, &app, [&] { ++changes; });
    const auto current = [&] { return feed.current(" track ", "SINGER"); };
    CHECK(!feed.connected() && current().source.isEmpty());
    feed.setPort(server.serverPort());
    CHECK(waitFor([&] { return feed.connected(); }));
    CHECK(current().text == "first" && current().source == "QQMusicMonitor");
    CHECK(current().startMs == 1000 && current().endMs == 1500);
    CHECK(current().offsets == QVector<quint16>({0, 100, 200, 300, 400}));
    CHECK(feed.current("other", "Singer").source.isEmpty());
    CHECK(feed.current("Track", "other").source.isEmpty());
    CHECK(waitFor([&] { return polls >= 2; }) && changes == 1);
    body.replace("1499", "1500");
    CHECK(waitFor([&] { return current().text.isEmpty() && !current().source.isEmpty(); }));
    CHECK(current().offsets.isEmpty() && current().next == "second");
    body.replace("1500", "1800");
    CHECK(waitFor([&] { return current().text == "second"; }));
    CHECK(current().previous == "first" && current().startMs == 1800 && current().endMs == 2300);
    body = R"({"title":"Other","artist":"Singer","current_time_ms":950,)"
           R"("lyrics":"[offset:50]\n[00:01][00:04]test\n[00:02]\n[00:03]other"})";
    CHECK(waitFor([&] { return feed.current("Other", "Singer").text == "test"; }));
    CHECK(current().source.isEmpty());
    body.replace("950", "1950");
    CHECK(waitFor([&] {
        const auto line = feed.current("Other", "Singer");
        return !line.source.isEmpty() && line.text.isEmpty();
    }));
    body = R"({"title":"Track","artist":"Singer","current_time":2,"lyrics":"[00:01.4]plain"})";
    CHECK(waitFor([&] { return current().text == "plain"; }));
    body = "{";
    CHECK(waitFor([&] { return !feed.connected(); }) && current().source.isEmpty());
    body = R"({"title":"Track","artist":"Singer","current_time_ms":1300,"lyrics":"[00:00]restored"})";
    CHECK(waitFor([&] { return current().text == "restored"; }));
    overrideResponse = "HTTP/1.1 302 Found\r\nLocation: /other\r\nContent-Length: 0\r\n\r\n";
    CHECK(waitFor([&] { return !feed.connected(); }) && unexpected == 0);
    overrideResponse.clear();
    CHECK(waitFor([&] { return feed.connected(); }));
    overrideResponse = "HTTP/1.1 200 OK\r\nContent-Length: 3000000\r\n\r\n";
    CHECK(waitFor([&] { return !feed.connected(); }));
    overrideResponse.clear();
    CHECK(waitFor([&] { return feed.connected(); }));
    stall = true;
    CHECK(waitFor([&] { return !feed.connected(); }, 2300));
    stall = false;
    CHECK(waitFor([&] { return feed.connected(); }));
    const int beforeStall = polls;
    stall = true;
    CHECK(waitFor([&] { return polls > beforeStall; }));
    feed.setPort(0);
    CHECK(!feed.connected() && current().source.isEmpty());
    const int stopped = polls;
    CHECK(!waitFor([&] { return feed.connected() || polls != stopped; }, 1100));
    CHECK(unexpected == 0);
    return 0;
}
