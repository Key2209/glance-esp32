#pragma once

#include <QMutex>
#include <QThread>
#include <QWaitCondition>
#include <QVector>

namespace glance {

int lyricAccent(const QVector<quint16> &offsets, int elapsedMs, int lengthMs);

class PeakDetector {
public:
    int sample(float peak, qint64 nowMs);
private:
    float fast_ = 0, slow_ = 0, previous_ = 0;
    qint64 lastMs_ = -201;
    bool initialized_ = false, armed_ = true;
};

class MusicPulse final : public QThread {
    Q_OBJECT
public:
    ~MusicPulse() override;
    void setActive(bool active);
signals:
    void pulse(int strength);
private:
    void run() override;
    QMutex mutex_;
    QWaitCondition changed_;
    bool active_ = false, closing_ = false;
};

}
