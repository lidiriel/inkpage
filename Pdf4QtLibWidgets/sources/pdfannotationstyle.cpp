// MIT License
//
// Copyright (c) 2018-2026 Jakub Melka and Contributors
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#include "pdfannotationstyle.h"

#include <QCoreApplication>
#include <QSettings>
#include <QPainter>
#include <QPixmap>

#include <array>
#include <cmath>

namespace pdf
{

static QSettings createSettings()
{
    return QSettings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(), QCoreApplication::applicationName());
}

PDFAnnotationStyle PDFAnnotationStyleSettings::getStyle(const QString& styleId, const PDFAnnotationStyle& defaultStyle)
{
    PDFAnnotationStyle style = defaultStyle;

    QSettings settings = createSettings();
    settings.beginGroup("AnnotationStyles");
    settings.beginGroup(styleId);

    const QColor strokeColor = settings.value("strokeColor", defaultStyle.strokeColor).value<QColor>();
    if (strokeColor.isValid())
    {
        style.strokeColor = strokeColor;
    }

    // Jakub Melka: invalid fill color is a valid value - it means, that the shape
    // is not filled at all. Therefore we must distinguish between "not stored yet"
    // and "stored as invalid".
    if (settings.contains("fillColor"))
    {
        style.fillColor = settings.value("fillColor").value<QColor>();
    }

    style.penWidth = qBound(0.0, settings.value("penWidth", defaultStyle.penWidth).toDouble(), 100.0);

    const QString fontFamily = settings.value("fontFamily", defaultStyle.fontFamily).toString();
    if (!fontFamily.isEmpty())
    {
        style.fontFamily = fontFamily;
    }
    style.fontSize = qBound(1.0, settings.value("fontSize", defaultStyle.fontSize).toDouble(), 400.0);

    const int lineStyle = settings.value("lineStyle", defaultStyle.lineStyle).toInt();
    if (lineStyle >= int(PDFAnnotationBorder::LineStyle::Solid) && lineStyle <= int(PDFAnnotationBorder::LineStyle::Dotted))
    {
        style.lineStyle = lineStyle;
    }

    const int textAlignment = settings.value("textAlignment", defaultStyle.textAlignment).toInt();
    if (textAlignment == Qt::AlignLeft || textAlignment == Qt::AlignHCenter || textAlignment == Qt::AlignRight)
    {
        style.textAlignment = textAlignment;
    }
    style.verticalText = settings.value("verticalText", defaultStyle.verticalText).toBool();

    settings.endGroup();
    settings.endGroup();

    return style;
}

void PDFAnnotationStyleSettings::setStyle(const QString& styleId, const PDFAnnotationStyle& style)
{
    QSettings settings = createSettings();
    settings.beginGroup("AnnotationStyles");
    settings.beginGroup(styleId);
    settings.setValue("strokeColor", style.strokeColor);
    settings.setValue("fillColor", style.fillColor);
    settings.setValue("penWidth", style.penWidth);
    settings.setValue("fontFamily", style.fontFamily);
    settings.setValue("fontSize", style.fontSize);
    settings.setValue("textAlignment", style.textAlignment);
    settings.setValue("verticalText", style.verticalText);
    settings.setValue("lineStyle", style.lineStyle);
    settings.endGroup();
    settings.endGroup();
}

void PDFAnnotationStyle::applyLineStyle(QPen& pen) const
{
    const PDFReal width = qMax<PDFReal>(pen.widthF(), 0.1);
    const std::vector<PDFReal> dashPattern = PDFAnnotationBorder::createDashPattern(getLineStyle(), width);
    if (dashPattern.empty())
    {
        pen.setStyle(Qt::SolidLine);
        return;
    }

    // The dash pattern of a pen is in the units of its width
    QList<qreal> penPattern;
    for (const PDFReal value : dashPattern)
    {
        penPattern << value / width;
    }
    pen.setDashPattern(penPattern);
}

QIcon PDFAnnotationStyleIcons::createLineStyleIcon(PDFAnnotationBorder::LineStyle lineStyle)
{
    const int size = 64;
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    PDFAnnotationStyle style;
    style.lineStyle = int(lineStyle);
    QPen pen(QColor(60, 60, 60), 7.0, Qt::SolidLine, Qt::RoundCap);
    style.applyLineStyle(pen);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(pen);
    painter.drawLine(QPointF(7, size / 2.0), QPointF(size - 7, size / 2.0));
    painter.end();

    return QIcon(pixmap);
}

QIcon PDFAnnotationStyleIcons::createAlignmentIcon(Qt::Alignment alignment)
{
    // Lines of a paragraph, long and short
    const int size = 64;
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setPen(QPen(QColor(60, 60, 60), 5.0, Qt::SolidLine, Qt::RoundCap));
    const std::array<int, 4> lengths = { 52, 34, 52, 34 };
    for (size_t i = 0; i < lengths.size(); ++i)
    {
        const int y = 14 + int(i) * 12;
        int left = 6;
        if (alignment.testFlag(Qt::AlignHCenter))
        {
            left = (size - lengths[i]) / 2;
        }
        else if (alignment.testFlag(Qt::AlignRight))
        {
            left = size - 6 - lengths[i];
        }
        painter.drawLine(left, y, left + lengths[i], y);
    }
    painter.end();

    return QIcon(pixmap);
}

QIcon PDFAnnotationStyleIcons::createVerticalTextIcon()
{
    // Three letters one below the other, as in a crossword
    const int size = 64;
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::TextAntialiasing);
    painter.setPen(QColor(60, 60, 60));
    QFont font = painter.font();
    font.setBold(true);
    font.setPixelSize(19);
    painter.setFont(font);
    const std::array<const char*, 3> letters = { "A", "B", "C" };
    for (size_t i = 0; i < letters.size(); ++i)
    {
        painter.drawText(QRect(0, 2 + int(i) * 20, size, 20), Qt::AlignCenter, QString::fromLatin1(letters[i]));
    }
    painter.end();

    return QIcon(pixmap);
}

QIcon PDFAnnotationStyleIcons::createLineEndingIcon(AnnotationLineEnding lineEnding, bool isStart)
{
    const int width = 96;
    const int height = 32;
    QPixmap pixmap(width, height);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    if (isStart)
    {
        // The start of the line is on the left
        painter.translate(width, 0);
        painter.scale(-1, 1);
    }

    const QColor color(60, 60, 60);
    painter.setPen(QPen(color, 3.0, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin));
    painter.setBrush(Qt::NoBrush);

    // The tip of the line, the size of the ending
    const QPointF tip(width - 12, height / 2.0);
    const qreal size = 9.0;
    qreal lineEnd = tip.x();

    switch (lineEnding)
    {
        case AnnotationLineEnding::Square:
            painter.drawRect(QRectF(tip.x() - size, tip.y() - size, 2 * size, 2 * size));
            lineEnd = tip.x() - size;
            break;

        case AnnotationLineEnding::Circle:
            painter.drawEllipse(tip, size, size);
            lineEnd = tip.x() - size;
            break;

        case AnnotationLineEnding::Diamond:
            painter.drawPolygon(QPolygonF({ tip + QPointF(size, 0), tip + QPointF(0, size), tip - QPointF(size, 0), tip - QPointF(0, size) }));
            lineEnd = tip.x() - size;
            break;

        case AnnotationLineEnding::OpenArrow:
            painter.drawPolyline(QPolygonF({ tip + QPointF(-1.5 * size, -size), tip, tip + QPointF(-1.5 * size, size) }));
            break;

        case AnnotationLineEnding::ClosedArrow:
            painter.setBrush(color);
            painter.drawPolygon(QPolygonF({ tip + QPointF(-1.5 * size, -size), tip, tip + QPointF(-1.5 * size, size) }));
            lineEnd = tip.x() - 1.5 * size;
            break;

        case AnnotationLineEnding::Butt:
            painter.drawLine(tip + QPointF(0, -size), tip + QPointF(0, size));
            break;

        case AnnotationLineEnding::ROpenArrow:
            painter.drawPolyline(QPolygonF({ tip + QPointF(1.5 * size, -size), tip, tip + QPointF(1.5 * size, size) }));
            break;

        case AnnotationLineEnding::RClosedArrow:
            painter.setBrush(color);
            painter.drawPolygon(QPolygonF({ tip + QPointF(1.5 * size, -size), tip, tip + QPointF(1.5 * size, size) }));
            break;

        case AnnotationLineEnding::Slash:
            painter.drawLine(tip + QPointF(-0.6 * size, size), tip + QPointF(0.6 * size, -size));
            break;

        case AnnotationLineEnding::None:
            break;
    }

    painter.setBrush(Qt::NoBrush);
    painter.drawLine(QPointF(6, tip.y()), QPointF(lineEnd, tip.y()));
    painter.end();

    return QIcon(pixmap);
}

QCursor PDFAnnotationCursors::createPenCursor(QColor color, PDFReal penWidth)
{
    const int size = 32;
    const qreal diameter = qBound(5.0, 3.0 + 2.0 * penWidth, 22.0);
    const QColor outline = color.lightness() < 160 ? QColor(Qt::white) : QColor(60, 60, 60);

    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(outline, 1.5));
    painter.setBrush(color);
    painter.drawEllipse(QPointF(size / 2.0, size / 2.0), diameter / 2.0, diameter / 2.0);
    painter.end();

    return QCursor(pixmap, size / 2, size / 2);
}

QCursor PDFAnnotationCursors::createEraserCursor(qreal diameter)
{
    diameter = qBound(4.0, diameter, 250.0);
    const int size = int(std::ceil(diameter)) + 4;

    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    const QPointF center(size / 2.0, size / 2.0);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(Qt::white, 3.0));
    painter.drawEllipse(center, diameter / 2.0, diameter / 2.0);
    painter.setPen(QPen(QColor(60, 60, 60), 1.0));
    painter.drawEllipse(center, diameter / 2.0, diameter / 2.0);
    painter.end();

    return QCursor(pixmap, size / 2, size / 2);
}

QCursor PDFAnnotationCursors::createDeleteCursor(bool isOverAnnotation)
{
    const int size = 32;
    const QPointF center(size / 2.0, size / 2.0);
    const qreal arm = 3.5;

    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(Qt::white, 1.5));
    painter.setBrush(isOverAnnotation ? QColor(198, 38, 46) : QColor(85, 87, 97));
    painter.drawEllipse(center, 9.0, 9.0);
    painter.setPen(QPen(Qt::white, 2.0, Qt::SolidLine, Qt::RoundCap));
    painter.drawLine(center + QPointF(-arm, -arm), center + QPointF(arm, arm));
    painter.drawLine(center + QPointF(arm, -arm), center + QPointF(-arm, arm));
    painter.end();

    return QCursor(pixmap, size / 2, size / 2);
}

QCursor PDFAnnotationCursors::createHighlighterCursor(QColor color)
{
    const int size = 32;
    QColor fill = color;
    fill.setAlpha(170);

    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(color.darker(160), 1.0));
    painter.setBrush(fill);
    painter.drawRect(QRectF(size / 2.0 - 4.0, size / 2.0 - 10.0, 8.0, 20.0));
    painter.end();

    return QCursor(pixmap, size / 2, size / 2);
}

QCursor PDFAnnotationCursors::createCrossCursor(QColor color)
{
    const int size = 32;
    const QPointF center(size / 2.0, size / 2.0);
    const qreal arm = 9.0;
    const QColor outline = color.lightness() < 160 ? QColor(Qt::white) : QColor(60, 60, 60);

    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);

    // Outline first, so the cross is visible on both light and dark content
    for (const QPen& pen : { QPen(outline, 4.0, Qt::SolidLine, Qt::RoundCap), QPen(color, 2.0, Qt::SolidLine, Qt::RoundCap) })
    {
        painter.setPen(pen);
        painter.drawLine(center - QPointF(arm, 0.0), center + QPointF(arm, 0.0));
        painter.drawLine(center - QPointF(0.0, arm), center + QPointF(0.0, arm));
    }
    painter.end();

    return QCursor(pixmap, size / 2, size / 2);
}

PDFAnnotationStyleHub::PDFAnnotationStyleHub() :
    BaseClass(nullptr)
{

}

PDFAnnotationStyleHub* PDFAnnotationStyleHub::getInstance()
{
    static PDFAnnotationStyleHub hub;
    return &hub;
}

void PDFAnnotationStyleHub::setActiveManager(PDFAnnotationStyleManager* manager)
{
    if (m_activeManager != manager)
    {
        m_activeManager = manager;
        Q_EMIT activeStyleChanged();
    }
}

void PDFAnnotationStyleHub::notifyStyleChanged(PDFAnnotationStyleManager* manager)
{
    if (manager && m_activeManager == manager)
    {
        Q_EMIT activeStyleChanged();
    }
}

PDFAnnotationStyleManager::PDFAnnotationStyleManager(QObject* parent,
                                                     StyleItems items,
                                                     PDFAnnotationStyle defaultStyle,
                                                     QString styleId) :
    BaseClass(parent),
    m_items(items),
    m_defaultStyle(std::move(defaultStyle)),
    m_styleId(std::move(styleId))
{
    m_style = PDFAnnotationStyleSettings::getStyle(m_styleId, m_defaultStyle);
}

PDFAnnotationStyleManager::~PDFAnnotationStyleManager()
{
    deactivateStyle();
}

void PDFAnnotationStyleManager::setStyle(PDFAnnotationStyle style)
{
    if (m_style == style)
    {
        return;
    }

    m_style = std::move(style);
    PDFAnnotationStyleSettings::setStyle(m_styleId, m_style);

    Q_EMIT styleChanged(m_style);
    PDFAnnotationStyleHub::getInstance()->notifyStyleChanged(this);
}

void PDFAnnotationStyleManager::setStyleId(QString styleId, PDFAnnotationStyle defaultStyle)
{
    if (m_styleId == styleId)
    {
        return;
    }

    m_styleId = std::move(styleId);
    m_defaultStyle = std::move(defaultStyle);
    m_style = PDFAnnotationStyleSettings::getStyle(m_styleId, m_defaultStyle);

    Q_EMIT styleChanged(m_style);
    PDFAnnotationStyleHub::getInstance()->notifyStyleChanged(this);
}

void PDFAnnotationStyleManager::reloadStyle()
{
    PDFAnnotationStyle style = PDFAnnotationStyleSettings::getStyle(m_styleId, m_defaultStyle);

    if (m_style != style)
    {
        m_style = std::move(style);
        Q_EMIT styleChanged(m_style);
        PDFAnnotationStyleHub::getInstance()->notifyStyleChanged(this);
    }
}

void PDFAnnotationStyleManager::activateStyle()
{
    // Jakub Melka: style can be changed by another tool, which shares the same
    // style id, so it must be reloaded before it is shown in the toolbar.
    reloadStyle();
    PDFAnnotationStyleHub::getInstance()->setActiveManager(this);
}

void PDFAnnotationStyleManager::deactivateStyle()
{
    PDFAnnotationStyleHub* hub = PDFAnnotationStyleHub::getInstance();
    if (hub->getActiveManager() == this)
    {
        hub->setActiveManager(nullptr);
    }
}

bool PDFAnnotationStyleManager::isStyleActive() const
{
    return PDFAnnotationStyleHub::getInstance()->getActiveManager() == this;
}

}   // namespace pdf
