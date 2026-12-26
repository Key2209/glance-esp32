#include "LyricOutput.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

namespace glance {
namespace {

QString resolvedPath(const QFileInfo &file)
{
    if (file.isSymLink()) {
        const QFileInfo target(file.symLinkTarget());
        const auto canonical = target.canonicalFilePath();
        return canonical.isEmpty() ? QDir::cleanPath(target.absoluteFilePath()) : canonical;
    }
    const auto canonical = file.canonicalFilePath();
    if (!canonical.isEmpty()) return canonical;
    const auto directory = file.canonicalPath();
    return directory.isEmpty() ? QDir::cleanPath(file.absoluteFilePath())
                               : QDir(directory).filePath(file.fileName());
}

}

QString LyricOutput::path() const
{
    const auto overridePath = qEnvironmentVariable("GLANCE_LYRIC_OUTPUT");
    if (!overridePath.isEmpty() && QDir::isAbsolutePath(overridePath))
        return QDir::cleanPath(overridePath);
    const auto directory = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return directory.isEmpty() ? QString{} : QDir(directory).filePath(QStringLiteral("current_lyric.txt"));
}

bool LyricOutput::publish(const QString &line, const QString &inputPath)
{
    const auto destination = path();
    if (destination.isEmpty()) return false;
    const QFileInfo output(destination);
    if (output.isSymLink() || (output.exists() && !output.isFile())) return false;
    if (!inputPath.isEmpty() &&
        resolvedPath(output).compare(resolvedPath(QFileInfo(inputPath)), Qt::CaseInsensitive) == 0)
        return false;

    static const QRegularExpression separators(QStringLiteral("[\\r\\n\\x{2028}\\x{2029}]+"));
    QString text = line;
    text.remove(QChar::ByteOrderMark).replace(separators, QStringLiteral(" "));
    const auto bytes = text.trimmed().toUtf8();
    if (output.exists() && output.size() == bytes.size()) {
        QFile current(destination);
        if (current.open(QIODevice::ReadOnly) && current.readAll() == bytes && current.error() == QFile::NoError)
            return true;
    }

    if (!QDir().mkpath(output.absolutePath())) return false;
    QSaveFile file(destination);
    file.setDirectWriteFallback(false);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
}

}
