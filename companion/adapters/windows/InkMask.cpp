#include "InkMask.h"

#include <QFont>
#include <QFontMetricsF>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QTextBoundaryFinder>
#include <cmath>

namespace glance {
namespace {

constexpr int maxBytes = 15000;
constexpr int em = 156;

int lineBreak(const QString &text, const QFont &font)
{
    const QFontMetricsF metrics(font);
    const qreal width = metrics.horizontalAdvance(text);
    if (width <= 12.1 * em) return 0;
    QTextBoundaryFinder breaks(QTextBoundaryFinder::Line, text);
    qreal best = width;
    int split = 0;
    for (int index = breaks.toNextBoundary(); index > 0 && index < text.size(); index = breaks.toNextBoundary()) {
        const auto before = text.left(index).trimmed();
        const auto after = text.mid(index).trimmed();
        if (before.isEmpty() || after.isEmpty()) continue;
        const qreal balance = std::abs(metrics.horizontalAdvance(before) - metrics.horizontalAdvance(after));
        const qreal score = balance - (before.back().isPunct() ? 1.7 * em : 0.);
        if (score < best) {
            best = score;
            split = index;
        }
    }
    return split;
}

QByteArray encode(const QImage &alpha)
{
    QByteArray runs;
    runs.reserve(8192);
    int shade = 0, length = 0;
    for (int row = 0; row < alpha.height(); ++row) {
        const auto *pixels = alpha.constScanLine(row);
        for (int col = 0; col < alpha.width(); ++col) {
            const int current = (pixels[col] + 42) / 85;
            if (length && (length == 64 || current != shade)) {
                runs.append(char((shade << 6) | (length - 1)));
                length = 0;
            }
            shade = current;
            ++length;
        }
    }
    if (length) runs.append(char((shade << 6) | (length - 1)));
    return runs;
}

}

InkMask renderInk(const QString &text, bool title, const QString &family)
{
    if (family.isEmpty() || text.isEmpty() || text.size() > 68 || text.toUcs4().size() > 34) return {};
    QFont font(family);
    font.setPixelSize(em);
    font.setHintingPreference(QFont::PreferNoHinting);
    const int boundary = title ? 0 : lineBreak(text, font);
    const int rows = boundary ? 2 : 1;
    QPainterPath paths[2];
    qreal width = 0, height = 0;
    for (int row = 0; row < rows; ++row) {
        const auto line = !boundary ? text : (row ? text.mid(boundary) : text.left(boundary));
        auto &path = paths[row];
        path.setFillRule(Qt::WindingFill);
        path.addText(QPointF(), font, line.trimmed());
        const auto bounds = path.boundingRect();
        if (bounds.isEmpty()) return {};
        path.translate(-bounds.center());
        width = qMax(width, bounds.width());
        height = qMax(height, bounds.height());
    }

    const int padding = boundary ? 6 : 4;
    const qreal stroke = title ? 2.4 : boundary ? 0.9 : 1.9;
    qreal scale = qMin((title ? 648. : 676.) / width, (title ? 174. : boundary ? 102. : 147.) / height);
    for (int pass = 0; pass < 5; ++pass) {
        InkMask mask;
        mask.width = (int(std::ceil(width * scale)) + 2 * padding + 3) & ~3;
        const int rowHeight = int(std::ceil(height * scale)) + 2 * padding;
        mask.height = rows * rowHeight;
        mask.split = boundary ? int(text.left(boundary).toUcs4().size()) : 0;
        QImage alpha(mask.width, mask.height, QImage::Format_Alpha8);
        if (alpha.isNull()) return {};
        alpha.fill(0);
        QPainter painter(&alpha);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setBrush(Qt::white);
        painter.setPen(QPen(Qt::white, qMin(stroke, 2.5 / scale), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        for (int row = 0; row < rows; ++row) {
            painter.save();
            painter.translate(mask.width * .5, rowHeight * (row + .5));
            painter.scale(scale, scale);
            painter.drawPath(paths[row]);
            painter.restore();
        }
        painter.end();
        mask.runs = encode(alpha);
        if (mask.runs.size() <= maxBytes) return mask;
        scale *= qBound(.60, .95 * maxBytes / mask.runs.size(), .89);
    }
    return {};
}

}
