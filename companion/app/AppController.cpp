#include "AppController.h"

#include <QDateTime>

namespace glance {

AppController::AppController(Desktop &desktop) : session_(desktop)
{
    countdown_.setTimerType(Qt::PreciseTimer);
    connect(&countdown_, &QTimer::timeout, this, [this] {
        session_.expirePairing(Session::Clock::now());
        if (pairing())
            emit countdownChanged();
        else
            publishConnection();
    });
    verification_.setSingleShot(true);
    connect(&verification_, &QTimer::timeout, this, [this] {
        session_.verify();
        publishConnection();
    });
    connect(&sampleTimer_, &QTimer::timeout, this, &AppController::sample);
    staleTimer_.setSingleShot(true);
    staleTimer_.setTimerType(Qt::PreciseTimer);
    connect(&staleTimer_, &QTimer::timeout, this, &AppController::metricsChanged);
    refreshPlayback();
    setSampling(true);
}

QString AppController::connectionText() const
{
    switch (session_.state()) {
    case Session::State::Online: return tr("已连接");
    case Session::State::AwaitingApproval: return tr("待确认");
    case Session::State::Verifying: return tr("校验中");
    case Session::State::Offline: break;
    }
    switch (session_.notice()) {
    case Session::Notice::Expired: return tr("请求已过期");
    case Session::Notice::Rejected: return tr("已拒绝");
    case Session::Notice::Revoked: return tr("已撤销");
    case Session::Notice::VerificationFailed: return tr("校验失败");
    case Session::Notice::None: return trusted() ? tr("已离线") : tr("未配对");
    }
    return {};
}

QString AppController::connectionHint() const
{
    if (authorized())
        return tr("会话已通过校验，终端可以查看电脑指标和控制播放。");
    if (verifying())
        return tr("正在校验新会话，暂不共享数据或接受控制。");
    if (pairing())
        return tr("请在倒计时结束前确认来自模拟终端的请求。");
    switch (session_.notice()) {
    case Session::Notice::Expired: return tr("30 秒内未确认，请重新发起配对。");
    case Session::Notice::Rejected: return tr("已拒绝本次请求，没有建立信任关系。");
    case Session::Notice::Revoked: return tr("信任记录已移除，再次连接需要重新配对。");
    case Session::Notice::VerificationFailed: return tr("会话校验失败，请关闭设置中的失败模拟后重试。");
    case Session::Notice::None: break;
    }
    return trusted() ? tr("设备仍受信任，重新连接时将再次校验会话。")
                     : tr("配对后，在终端查看电脑指标、控制媒体播放。");
}

void AppController::publishConnection()
{
    if (!pairing())
        countdown_.stop();
    else if (!countdown_.isActive())
        countdown_.start(1000);
    if (!verifying())
        verification_.stop();
    else if (!verification_.isActive())
        verification_.start(650);
    emit countdownChanged();
    emit connectionChanged();
    emit metricsChanged();
    refreshPlayback();
}

void AppController::requestPairing()
{
    session_.requestPairing(Session::Clock::now());
    publishConnection();
}

void AppController::decidePairing(bool allow)
{
    session_.decidePairing(allow, Session::Clock::now());
    publishConnection();
}

void AppController::reconnect()
{
    session_.reconnect();
    publishConnection();
}

void AppController::disconnectDevice()
{
    session_.disconnect();
    publishConnection();
}

void AppController::revoke()
{
    session_.revoke();
    publishConnection();
}

void AppController::setSampling(bool enabled)
{
    if (sampling() == enabled)
        return;
    if (enabled) {
        sampleTimer_.start(1000);
        sample();
    } else {
        sampleTimer_.stop();
        emit metricsChanged();
    }
}

void AppController::sample()
{
    const auto metrics = session_.sample(Session::Clock::now());
    const auto timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(metrics.sampledAt.time_since_epoch());
    sampledAt_ = QDateTime::fromMSecsSinceEpoch(timeMs.count()).toString(QStringLiteral("HH:mm:ss"));
    cpuHistory_.append(metrics.cpuPercent);
    memoryHistory_.append(metrics.memoryPercent);
    if (cpuHistory_.size() > 60) {
        cpuHistory_.removeFirst();
        memoryHistory_.removeFirst();
    }
    staleTimer_.start(5001);
    emit metricsChanged();
}

QString AppController::trackTitle() const
{
    return playback_ ? QString::fromStdString(playback_->title) : QString();
}

QString AppController::artist() const
{
    return playback_ ? QString::fromStdString(playback_->artist) : QString();
}

void AppController::refreshPlayback()
{
    playback_ = session_.playback();
    mediaFeedback_.clear();
    emit playbackChanged();
}

void AppController::control(MediaCommand command)
{
    const auto result = session_.control(command);
    playback_ = session_.playback();
    switch (result) {
    case MediaResult::Success: mediaFeedback_ = tr("播放器已执行指令"); break;
    case MediaResult::Unauthorized: mediaFeedback_ = tr("请先连接并校验终端"); break;
    case MediaResult::NoPlayer: mediaFeedback_ = tr("没有可用的播放器"); break;
    case MediaResult::Unsupported: mediaFeedback_ = tr("播放器不支持此操作"); break;
    case MediaResult::Failed: mediaFeedback_ = tr("操作失败，请重试"); break;
    }
    emit playbackChanged();
}

}
