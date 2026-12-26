#include "adapters/windows/LyricOutput.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <iostream>

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::cerr << __FILE__ << ':' << __LINE__ << " check failed\n"; \
        return 1; \
    } \
} while (false)

static QByteArray contents(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
}

int main(int argc, char **argv)
{
    QCoreApplication application(argc, argv);
    QTemporaryDir directory;
    CHECK(directory.isValid());
    glance::LyricOutput output;
    CHECK(qputenv("GLANCE_LYRIC_OUTPUT", "relative.txt"));
    CHECK(output.path() == QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
                               .filePath("current_lyric.txt"));
    const auto path = directory.filePath("nested/current_lyric.txt");
    CHECK(qputenv("GLANCE_LYRIC_OUTPUT", path.toLocal8Bit()));
    CHECK(output.path() == path);
    CHECK(!output.publish("blocked", directory.filePath("nested/../nested/CURRENT_LYRIC.txt")));
    CHECK(!QFileInfo::exists(path));
    CHECK(output.publish(QStringLiteral("\ufeff测试甲\r\n测试乙\n")));
    CHECK(contents(path) == QByteArray(u8"测试甲 测试乙"));
    QFile original(path);
    CHECK(original.open(QIODevice::ReadWrite));
    CHECK(original.setFileTime(QDateTime::currentDateTime().addDays(-1), QFileDevice::FileModificationTime));
    original.close();
    const auto timestamp = QFileInfo(path).lastModified();
    CHECK(output.publish(QStringLiteral("测试甲 测试乙")));
    CHECK(QFileInfo(path).lastModified() == timestamp);
    CHECK(!output.publish("blocked", QDir::toNativeSeparators(path.toUpper())));
    CHECK(contents(path) == QByteArray(u8"测试甲 测试乙"));
    CHECK(output.publish(QStringLiteral("测试甲 测试丙")));
    CHECK(contents(path) == QByteArray(u8"测试甲 测试丙"));
    CHECK(QFile::remove(path));
    CHECK(output.publish(QStringLiteral("测试甲 测试丙")));
    CHECK(contents(path) == QByteArray(u8"测试甲 测试丙"));
    CHECK(output.publish({}));
    CHECK(QFileInfo(path).isFile() && QFileInfo(path).size() == 0);
    const auto link = directory.filePath("shortcut.lnk");
    if (QFile::link(path, link) && QFileInfo(link).isSymLink()) {
        CHECK(!output.publish("blocked", link));
        CHECK(qputenv("GLANCE_LYRIC_OUTPUT", link.toLocal8Bit()));
        CHECK(!output.publish("blocked"));
        CHECK(QFileInfo(link).isSymLink() && QFileInfo(path).size() == 0);
    }
    CHECK(qputenv("GLANCE_LYRIC_OUTPUT", directory.path().toLocal8Bit()));
    CHECK(!output.publish("blocked"));
    CHECK(QFileInfo(directory.path()).isDir());
    return 0;
}
