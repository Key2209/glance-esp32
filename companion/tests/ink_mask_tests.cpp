#include "adapters/windows/InkMask.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QImage>
#include <iostream>

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::cerr << __LINE__ << ": " #condition " failed\n"; \
        return 1; \
    } \
} while (false)

static QImage decode(const glance::InkMask &mask)
{
    if (mask.width < 4 || mask.width > 768 || mask.width % 4 || mask.height < 1 || mask.height > 240 ||
        mask.runs.isEmpty() || mask.runs.size() > 15000 || (mask.split && mask.height % 2)) return {};
    QImage image(mask.width, mask.height, QImage::Format_Grayscale8);
    int position = 0, solid = 0, soft = 0;
    for (const auto byte : mask.runs) {
        const int shade = (uchar(byte) >> 6) * 85;
        for (int left = (byte & 63) + 1; left; --left, ++position) {
            const int row = position / mask.width;
            const int col = position % mask.width;
            if (row >= mask.height || (shade && (!col || col == mask.width - 1 || !row ||
                row == mask.height - 1 || (mask.split && row == mask.height / 2)))) return {};
            image.scanLine(row)[col] = uchar(shade);
            if (shade == 255) ++solid;
            else if (shade) ++soft;
        }
    }
    return position == mask.width * mask.height && soft && solid ? image : QImage{};
}

int main(int argc, char **argv)
{
    QGuiApplication application(argc, argv);
    const auto fontPath = QFileInfo(QString::fromUtf8(__FILE__)).dir().filePath("../ui/fonts/MaShanZheng-Regular.ttf");
    const int fontId = QFontDatabase::addApplicationFont(fontPath);
    const auto families = QFontDatabase::applicationFontFamilies(fontId);
    CHECK(!families.isEmpty());
    const auto family = families.first();
    CHECK(glance::renderInk("   ", false, family).runs.isEmpty());
    CHECK(glance::renderInk("Title", true, {}).runs.isEmpty());
    CHECK(glance::renderInk(QString(35, 'a'), false, family).runs.isEmpty());

    const bool exporting = argc == 3 && QString::fromLocal8Bit(argv[1]) == "--export";
    QDir directory(exporting ? application.arguments().last() : QString());
    if (exporting) CHECK(directory.mkpath("."));
    struct Example { QString name, text; bool title, split; };
    const Example examples[] = {
        {"title", QStringLiteral("最佳损友"), true, false},
        {"line", QStringLiteral("奇在奇在"), false, false},
        {"long", QStringLiteral("沿着窗台的那道光，走过每一个安静的街角"), false, true},
        {"single", QStringLiteral("风"), false, false},
        {"latin", QStringLiteral("Summer at the pier"), false, false},
        {"mix", QStringLiteral("星光与白昼 Nightfall"), false, false},
        {"limit", QString(34, QChar(0x9732)), false, true},
        {"wide", QStringLiteral("横穿安静街巷与明亮夏日的微风"), true, false}
    };
    for (const auto &example : examples) {
        const auto mask = glance::renderInk(example.text, example.title, family);
        const auto image = decode(mask);
        CHECK(!image.isNull());
        CHECK((mask.split > 0) == example.split);
        CHECK(mask.split < example.text.toUcs4().size());
        CHECK(mask.runs == glance::renderInk(example.text, example.title, family).runs);
        if (exporting) {
            QFile output(directory.filePath(example.name + ".rle"));
            CHECK(output.open(QIODevice::WriteOnly));
            CHECK(output.write(mask.runs) == mask.runs.size());
            CHECK(image.save(directory.filePath(example.name + ".png")));
            std::cout << example.name.toStdString() << ' ' << mask.width << ' ' << mask.height << ' '
                      << mask.split << ' ' << mask.runs.size() << '\n';
        }
    }
    return 0;
}
