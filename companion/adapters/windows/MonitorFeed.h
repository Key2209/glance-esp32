#pragma once

#include "Lyrics.h"
#include <QNetworkAccessManager>
#include <QTimer>

namespace glance {

class MonitorFeed final : public QObject {
    Q_OBJECT
public:
    explicit MonitorFeed(QObject *parent = nullptr);
    ~MonitorFeed() override;
    void setPort(quint16 port);
    LyricLine current(const QString &title, const QString &artist) const;
    bool connected() const { return connected_; }

signals:
    void changed();

private:
    void poll();
    void finish();
    void cancel();
    void publish(bool connected, QString title = {}, QString artist = {}, LyricLine line = {});

    QNetworkAccessManager network_;
    QNetworkReply *reply_ = nullptr;
    QTimer timer_;
    quint16 port_ = 0;
    int retryMs_ = 600;
    bool connected_ = false;
    QString title_, artist_;
    LyricLine line_;
};

}
