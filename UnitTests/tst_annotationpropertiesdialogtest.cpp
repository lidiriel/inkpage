// inkpage - a simple PDF editor for Linux
// Copyright (C) 2026 Ludovic Mercier
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.


#include "pdfannotationpropertiesdialog.h"
#include "pdfannotationmanipulator.h"
#include "pdfdocumentbuilder.h"
#include "pdffontdialog.h"
#include "pdfannotationstyle.h"

#include <QtTest>
#include <QLabel>
#include <QSlider>
#include <QTimer>
#include <QCheckBox>
#include <QComboBox>
#include <QPushButton>
#include <QFormLayout>
#include <QApplication>
#include <QPlainTextEdit>
#include <QDoubleSpinBox>

using namespace pdf;

class AnnotationPropertiesDialogTest : public QObject
{
    Q_OBJECT

private slots:
    void inlineTextWindowShowsProperties();
    void inlineTextWindowChangesProperties();
    void borderRowsFollowBorder();
    void fontButtonOpensFontWindow();
    void shapeWindowHasNoText();
    void lineStyleIcons();
    void lineWindowHasArrows();
    void closedShapesHaveNoArrows();
    void shapeOpacityNeedsFill();
    void penWindow();
    void highlighterWindow();

private:
    /// Document with the annotations of the shape tools, the pen and the highlighter
    struct Annotations
    {
        PDFDocument document;
        PDFObjectReference line;
        PDFObjectReference polyline;
        PDFObjectReference polygon;
        PDFObjectReference circle;
        PDFObjectReference ink;
        PDFObjectReference highlighter;
    };
    static Annotations createAnnotations();

    /// Applies the properties of the window to the annotation and reads them again
    static PDFAnnotationProperties apply(const PDFDocument& document, PDFObjectReference annotation, const PDFAnnotationPropertiesDialog& dialog);

    /// Creates a document with an inline text (centered, 12 pt Helvetica, dark blue text)
    /// and a rectangle, and returns the properties of the annotation
    static PDFAnnotationProperties properties(bool isInlineText);

    template<typename T>
    static T* child(const QWidget& parent, const char* name)
    {
        T* widget = parent.findChild<T*>(name);
        if (!widget)
        {
            qWarning("Missing child %s", name);
        }
        return widget;
    }

    /// Returns true, if the row of the widget is visible in the form
    static bool isRowVisible(QWidget* widget);
};

PDFAnnotationProperties AnnotationPropertiesDialogTest::properties(bool isInlineText)
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 400, 400));
    PDFFreeTextStyle style;
    style.fontFamily = "Helvetica";
    style.fontSize = 12.0;
    style.textColor = Qt::darkBlue;
    style.textAlignment = TextAlignment(Qt::AlignHCenter | Qt::AlignTop);
    const PDFObjectReference freeText = builder.createAnnotationFreeText(page, QRectF(100, 100, 100, 50), "Title", "Subject", "Hello\nWorld", style, false);
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(100, 200, 50, 30), 2.0, Qt::yellow, Qt::red, "Title", "Subject", "Contents");
    const PDFDocument document = builder.build();
    return PDFAnnotationManipulator::getProperties(&document.getStorage(), isInlineText ? freeText : square);
}

bool AnnotationPropertiesDialogTest::isRowVisible(QWidget* widget)
{
    QFormLayout* layout = widget ? qobject_cast<QFormLayout*>(widget->parentWidget()->findChild<QFormLayout*>()) : nullptr;
    return layout && layout->indexOf(widget) != -1 && layout->isRowVisible(widget);
}

void AnnotationPropertiesDialogTest::inlineTextWindowShowsProperties()
{
    PDFAnnotationPropertiesDialog dialog(properties(true), nullptr);
    QCOMPARE(dialog.windowTitle(), QString("Edit Inline Text"));

    QPlainTextEdit* textEdit = child<QPlainTextEdit>(dialog, "textEdit");
    QVERIFY(textEdit);
    QCOMPARE(textEdit->toPlainText(), QString("Hello\nWorld"));
    QCOMPARE(textEdit->font().pointSizeF(), 12.0);
    QVERIFY(child<QPushButton>(dialog, "fontButton")->text().contains("Helvetica"));
    QVERIFY(child<QToolButton>(dialog, "alignCenterButton")->isChecked());
    QVERIFY(!child<QToolButton>(dialog, "alignLeftButton")->isChecked());
    QCOMPARE(child<PDFColorButton>(dialog, "textColorButton")->getColor().rgb(), QColor(Qt::darkBlue).rgb());

    // A new inline text has no background and no border: the border width and style are hidden
    QVERIFY(child<QCheckBox>(dialog, "noFillCheckBox")->isChecked());
    QVERIFY(!child<PDFColorButton>(dialog, "fillColorButton")->isEnabled());
    QVERIFY(child<QCheckBox>(dialog, "noStrokeCheckBox")->isChecked());
    QVERIFY(!child<PDFColorButton>(dialog, "strokeColorButton")->isEnabled());
    QVERIFY(!isRowVisible(child<QDoubleSpinBox>(dialog, "borderWidthSpinBox")));
    QVERIFY(!isRowVisible(child<QComboBox>(dialog, "lineStyleComboBox")));
    QCOMPARE(child<QSlider>(dialog, "opacitySlider")->value(), 100);
    QCOMPARE(child<QLabel>(dialog, "opacityLabel")->text(), QString("100 %"));

    // Nothing changed: the properties are the same
    const PDFAnnotationProperties result = dialog.getProperties();
    const PDFAnnotationProperties original = properties(true);
    QCOMPARE(result.text, original.text);
    QCOMPARE(result.fontFamily, original.fontFamily);
    QCOMPARE(result.fontSize, original.fontSize);
    QCOMPARE(result.alignment, original.alignment);
    QCOMPARE(result.textColor.rgb(), original.textColor.rgb());
    QVERIFY(!result.fillColor.isValid());
    QVERIFY(!result.strokeColor.isValid());
    QCOMPARE(result.fillOpacity, 1.0);
}

void AnnotationPropertiesDialogTest::inlineTextWindowChangesProperties()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 400, 400));
    const PDFObjectReference freeText = builder.createAnnotationFreeText(page, QRectF(100, 100, 100, 50), "Title", "Subject", "Hello", PDFFreeTextStyle(), false);
    const PDFDocument document = builder.build();

    PDFAnnotationPropertiesDialog dialog(PDFAnnotationManipulator::getProperties(&document.getStorage(), freeText), nullptr);
    child<QPlainTextEdit>(dialog, "textEdit")->setPlainText("New text\nSecond line");
    dialog.setTextFont("Courier", 16.0);
    QVERIFY(child<QPushButton>(dialog, "fontButton")->text().contains("Courier"));
    QCOMPARE(child<QPlainTextEdit>(dialog, "textEdit")->font().pointSizeF(), 16.0);
    child<QToolButton>(dialog, "alignRightButton")->click();
    child<PDFColorButton>(dialog, "textColorButton")->setColor(Qt::red);
    QCOMPARE(child<QPlainTextEdit>(dialog, "textEdit")->palette().color(QPalette::Text).rgb(), QColor(Qt::red).rgb());
    child<QCheckBox>(dialog, "noFillCheckBox")->setChecked(false);
    child<PDFColorButton>(dialog, "fillColorButton")->setColor(Qt::yellow);
    child<QCheckBox>(dialog, "noStrokeCheckBox")->setChecked(false);
    child<PDFColorButton>(dialog, "strokeColorButton")->setColor(Qt::green);
    child<QDoubleSpinBox>(dialog, "borderWidthSpinBox")->setValue(2.5);
    QComboBox* lineStyleComboBox = child<QComboBox>(dialog, "lineStyleComboBox");
    lineStyleComboBox->setCurrentIndex(lineStyleComboBox->findData(int(PDFAnnotationBorder::LineStyle::Dotted)));
    child<QSlider>(dialog, "opacitySlider")->setValue(40);
    QCOMPARE(child<QLabel>(dialog, "opacityLabel")->text(), QString("40 %"));

    // The properties of the window are written into the annotation
    PDFDocumentBuilder modifyBuilder(&document);
    QVERIFY(PDFAnnotationManipulator::setProperties(&modifyBuilder, freeText, dialog.getProperties()));
    const PDFDocument modified = modifyBuilder.build();
    const PDFAnnotationProperties result = PDFAnnotationManipulator::getProperties(&modified.getStorage(), freeText);
    QCOMPARE(result.text, QString("New text\nSecond line"));
    QCOMPARE(result.fontFamily, QString("Courier"));
    QCOMPARE(result.fontSize, 16.0);
    QCOMPARE(result.alignment, Qt::Alignment(Qt::AlignRight));
    QCOMPARE(result.textColor.rgb(), QColor(Qt::red).rgb());
    QCOMPARE(result.fillColor.rgb(), QColor(Qt::yellow).rgb());
    QCOMPARE(result.strokeColor.rgb(), QColor(Qt::green).rgb());
    QCOMPARE(result.borderWidth, 2.5);
    QCOMPARE(result.lineStyle, PDFAnnotationBorder::LineStyle::Dotted);
    QCOMPARE(result.fillOpacity, 0.4);

    // The window shows the border of the modified annotation, it can be removed again
    PDFAnnotationPropertiesDialog secondDialog(result, nullptr);
    QVERIFY(!child<QCheckBox>(secondDialog, "noStrokeCheckBox")->isChecked());
    QCOMPARE(child<QDoubleSpinBox>(secondDialog, "borderWidthSpinBox")->value(), 2.5);
    child<QCheckBox>(secondDialog, "noStrokeCheckBox")->setChecked(true);
    child<QCheckBox>(secondDialog, "noFillCheckBox")->setChecked(true);
    QVERIFY(!secondDialog.getProperties().strokeColor.isValid());
    QVERIFY(!secondDialog.getProperties().fillColor.isValid());
}

void AnnotationPropertiesDialogTest::borderRowsFollowBorder()
{
    PDFAnnotationPropertiesDialog dialog(properties(true), nullptr);
    QCheckBox* noStrokeCheckBox = child<QCheckBox>(dialog, "noStrokeCheckBox");
    QDoubleSpinBox* borderWidthSpinBox = child<QDoubleSpinBox>(dialog, "borderWidthSpinBox");
    QComboBox* lineStyleComboBox = child<QComboBox>(dialog, "lineStyleComboBox");

    // A border set with a color gets the width of 1 point
    noStrokeCheckBox->setChecked(false);
    QVERIFY(child<PDFColorButton>(dialog, "strokeColorButton")->isEnabled());
    QVERIFY(isRowVisible(borderWidthSpinBox));
    QVERIFY(isRowVisible(lineStyleComboBox));
    QCOMPARE(borderWidthSpinBox->value(), 1.0);
    QCOMPARE(lineStyleComboBox->count(), 4);

    noStrokeCheckBox->setChecked(true);
    QVERIFY(!isRowVisible(borderWidthSpinBox));
    QVERIFY(!isRowVisible(lineStyleComboBox));
}

void AnnotationPropertiesDialogTest::fontButtonOpensFontWindow()
{
    PDFAnnotationPropertiesDialog dialog(properties(true), nullptr);
    bool isFontWindowShown = false;
    QTimer::singleShot(0, [&isFontWindowShown]()
    {
        if (PDFFontDialog* fontDialog = qobject_cast<PDFFontDialog*>(QApplication::activeModalWidget()))
        {
            isFontWindowShown = true;
            QCOMPARE(fontDialog->getFontSize(), 12.0);
            fontDialog->setFontFamily("Courier");
            fontDialog->setFontSize(20.0);
            fontDialog->accept();
        }
    });
    child<QPushButton>(dialog, "fontButton")->click();

    QVERIFY(isFontWindowShown);
    QCOMPARE(dialog.getProperties().fontFamily, QString("Courier"));
    QCOMPARE(dialog.getProperties().fontSize, 20.0);
}

void AnnotationPropertiesDialogTest::shapeWindowHasNoText()
{
    PDFAnnotationPropertiesDialog dialog(properties(false), nullptr);
    QCOMPARE(dialog.windowTitle(), QString("Edit Shape"));
    QVERIFY(child<QPlainTextEdit>(dialog, "textEdit")->isHidden());
    QVERIFY(child<QPushButton>(dialog, "fontButton")->isHidden());
    QVERIFY(child<PDFColorButton>(dialog, "textColorButton")->isHidden());

    // The line of a shape cannot be removed, its width and style are shown
    QVERIFY(child<QCheckBox>(dialog, "noStrokeCheckBox")->isHidden());
    QCOMPARE(child<PDFColorButton>(dialog, "strokeColorButton")->getColor().rgb(), QColor(Qt::red).rgb());
    QCOMPARE(child<PDFColorButton>(dialog, "fillColorButton")->getColor().rgb(), QColor(Qt::yellow).rgb());
    QVERIFY(isRowVisible(child<QDoubleSpinBox>(dialog, "borderWidthSpinBox")));
    QCOMPARE(child<QDoubleSpinBox>(dialog, "borderWidthSpinBox")->value(), 2.0);

    const PDFAnnotationProperties result = dialog.getProperties();
    QCOMPARE(result.strokeColor.rgb(), QColor(Qt::red).rgb());
    QCOMPARE(result.fillColor.rgb(), QColor(Qt::yellow).rgb());
    QCOMPARE(result.borderWidth, 2.0);
}

void AnnotationPropertiesDialogTest::lineStyleIcons()
{
    for (const PDFAnnotationBorder::LineStyle lineStyle : { PDFAnnotationBorder::LineStyle::Solid, PDFAnnotationBorder::LineStyle::Dashed })
    {
        QVERIFY(!PDFAnnotationStyleIcons::createLineStyleIcon(lineStyle).isNull());
    }
    QVERIFY(!PDFAnnotationStyleIcons::createAlignmentIcon(Qt::AlignRight).isNull());
    QVERIFY(!PDFAnnotationStyleIcons::createLineEndingIcon(AnnotationLineEnding::ClosedArrow, true).isNull());
}

AnnotationPropertiesDialogTest::Annotations AnnotationPropertiesDialogTest::createAnnotations()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 400, 400));
    const QPolygonF triangle = { QPointF(50, 50), QPointF(150, 50), QPointF(100, 150) };
    const QPolygonF inkPoints = { QPointF(10, 10), QPointF(20, 30), QPointF(40, 15) };

    Annotations annotations;
    annotations.line = builder.createAnnotationLine(page, QRectF(0, 0, 200, 100), QPointF(10, 10), QPointF(110, 60), 2.0, Qt::red, Qt::blue,
                                                    "Title", "Subject", "Contents", AnnotationLineEnding::None, AnnotationLineEnding::OpenArrow);
    annotations.polyline = builder.createAnnotationPolyline(page, triangle, 2.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents",
                                                            AnnotationLineEnding::Circle, AnnotationLineEnding::None);
    annotations.polygon = builder.createAnnotationPolygon(page, triangle, 2.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    annotations.circle = builder.createAnnotationCircle(page, QRectF(200, 100, 50, 30), 2.0, QColor(), Qt::black, "Title", "Subject", "Contents");
    annotations.ink = builder.createAnnotationInk(page, inkPoints, 2.0, Qt::red, "Title", "Subject", "Contents");
    annotations.highlighter = builder.createAnnotationInk(page, inkPoints, 8.0, Qt::yellow, "Title", "Subject", "Contents");
    builder.setAnnotationBlendMode(annotations.highlighter, BlendMode::Multiply);
    annotations.document = builder.build();
    return annotations;
}

PDFAnnotationProperties AnnotationPropertiesDialogTest::apply(const PDFDocument& document, PDFObjectReference annotation, const PDFAnnotationPropertiesDialog& dialog)
{
    PDFDocumentBuilder builder(&document);
    PDFAnnotationManipulator::setProperties(&builder, annotation, dialog.getProperties());
    const PDFDocument modified = builder.build();
    return PDFAnnotationManipulator::getProperties(&modified.getStorage(), annotation);
}

void AnnotationPropertiesDialogTest::lineWindowHasArrows()
{
    const Annotations annotations = createAnnotations();
    PDFAnnotationPropertiesDialog dialog(PDFAnnotationManipulator::getProperties(&annotations.document.getStorage(), annotations.line), nullptr);
    QCOMPARE(dialog.windowTitle(), QString("Edit Line"));

    // A line has no background, it has a start and an end with all the PDF line endings
    QVERIFY(child<PDFColorButton>(dialog, "fillColorButton")->isHidden());
    QVERIFY(child<QSlider>(dialog, "opacitySlider")->isHidden());
    QComboBox* startComboBox = child<QComboBox>(dialog, "startLineEndingComboBox");
    QComboBox* endComboBox = child<QComboBox>(dialog, "endLineEndingComboBox");
    QVERIFY(isRowVisible(startComboBox));
    QVERIFY(isRowVisible(endComboBox));
    QCOMPARE(startComboBox->count(), 10);
    QCOMPARE(AnnotationLineEnding(startComboBox->currentData().toInt()), AnnotationLineEnding::None);
    QCOMPARE(AnnotationLineEnding(endComboBox->currentData().toInt()), AnnotationLineEnding::OpenArrow);
    for (int i = 0; i < startComboBox->count(); ++i)
    {
        QVERIFY(!startComboBox->itemIcon(i).isNull());
    }

    // Double arrow, the interior color (fill of the closed arrows) is kept
    startComboBox->setCurrentIndex(startComboBox->findData(int(AnnotationLineEnding::ClosedArrow)));
    endComboBox->setCurrentIndex(endComboBox->findData(int(AnnotationLineEnding::ClosedArrow)));
    child<PDFColorButton>(dialog, "strokeColorButton")->setColor(Qt::green);
    child<QDoubleSpinBox>(dialog, "borderWidthSpinBox")->setValue(4.0);
    QComboBox* lineStyleComboBox = child<QComboBox>(dialog, "lineStyleComboBox");
    lineStyleComboBox->setCurrentIndex(lineStyleComboBox->findData(int(PDFAnnotationBorder::LineStyle::Dashed)));

    const PDFAnnotationProperties result = apply(annotations.document, annotations.line, dialog);
    QCOMPARE(result.startLineEnding, AnnotationLineEnding::ClosedArrow);
    QCOMPARE(result.endLineEnding, AnnotationLineEnding::ClosedArrow);
    QCOMPARE(result.strokeColor.rgb(), QColor(Qt::green).rgb());
    QCOMPARE(result.fillColor.rgb(), QColor(Qt::red).rgb());
    QCOMPARE(result.borderWidth, 4.0);
    QCOMPARE(result.lineStyle, PDFAnnotationBorder::LineStyle::Dashed);

    PDFAnnotationPropertiesDialog polylineDialog(PDFAnnotationManipulator::getProperties(&annotations.document.getStorage(), annotations.polyline), nullptr);
    QCOMPARE(polylineDialog.windowTitle(), QString("Edit Line"));
    QCOMPARE(AnnotationLineEnding(child<QComboBox>(polylineDialog, "startLineEndingComboBox")->currentData().toInt()), AnnotationLineEnding::Circle);

    // A polyline has a background (filled like a polygon) and its opacity
    QVERIFY(!child<PDFColorButton>(polylineDialog, "fillColorButton")->isHidden());
    QCOMPARE(child<PDFColorButton>(polylineDialog, "fillColorButton")->getColor().rgb(), QColor(Qt::yellow).rgb());
    QVERIFY(!child<QCheckBox>(polylineDialog, "noFillCheckBox")->isChecked());
    QSlider* opacitySlider = child<QSlider>(polylineDialog, "opacitySlider");
    QVERIFY(!opacitySlider->isHidden() && opacitySlider->isEnabled());
    child<PDFColorButton>(polylineDialog, "fillColorButton")->setColor(Qt::cyan);
    opacitySlider->setValue(40);
    const PDFAnnotationProperties polylineResult = apply(annotations.document, annotations.polyline, polylineDialog);
    QCOMPARE(polylineResult.fillColor.rgb(), QColor(Qt::cyan).rgb());
    QCOMPARE(polylineResult.fillOpacity, 0.4);
    QCOMPARE(polylineResult.strokeOpacity, 1.0);

    child<QCheckBox>(polylineDialog, "noFillCheckBox")->setChecked(true);
    QVERIFY(!opacitySlider->isEnabled());
    QVERIFY(!apply(annotations.document, annotations.polyline, polylineDialog).fillColor.isValid());
}

void AnnotationPropertiesDialogTest::closedShapesHaveNoArrows()
{
    const Annotations annotations = createAnnotations();
    PDFAnnotationPropertiesDialog dialog(PDFAnnotationManipulator::getProperties(&annotations.document.getStorage(), annotations.polygon), nullptr);
    QCOMPARE(dialog.windowTitle(), QString("Edit Shape"));
    QVERIFY(child<QComboBox>(dialog, "startLineEndingComboBox")->isHidden());
    QVERIFY(child<QComboBox>(dialog, "endLineEndingComboBox")->isHidden());
    QVERIFY(!child<PDFColorButton>(dialog, "fillColorButton")->isHidden());
    QVERIFY(!child<QSlider>(dialog, "opacitySlider")->isHidden());
}

void AnnotationPropertiesDialogTest::shapeOpacityNeedsFill()
{
    const Annotations annotations = createAnnotations();
    PDFAnnotationPropertiesDialog dialog(PDFAnnotationManipulator::getProperties(&annotations.document.getStorage(), annotations.circle), nullptr);

    // The circle has no fill: its opacity cannot be set
    QCheckBox* noFillCheckBox = child<QCheckBox>(dialog, "noFillCheckBox");
    QSlider* opacitySlider = child<QSlider>(dialog, "opacitySlider");
    QVERIFY(noFillCheckBox->isChecked());
    QVERIFY(!opacitySlider->isEnabled());

    noFillCheckBox->setChecked(false);
    QVERIFY(opacitySlider->isEnabled());
    child<PDFColorButton>(dialog, "fillColorButton")->setColor(Qt::cyan);
    opacitySlider->setValue(30);

    // The opacity of a shape is the opacity of its background, the line stays opaque
    const PDFAnnotationProperties result = apply(annotations.document, annotations.circle, dialog);
    QCOMPARE(result.fillColor.rgb(), QColor(Qt::cyan).rgb());
    QCOMPARE(result.fillOpacity, 0.3);
    QCOMPARE(result.strokeOpacity, 1.0);
}

void AnnotationPropertiesDialogTest::penWindow()
{
    const Annotations annotations = createAnnotations();
    PDFAnnotationPropertiesDialog dialog(PDFAnnotationManipulator::getProperties(&annotations.document.getStorage(), annotations.ink), nullptr);
    QCOMPARE(dialog.windowTitle(), QString("Edit Pen Stroke"));
    QCOMPARE(child<PDFColorButton>(dialog, "strokeColorButton")->getColor().rgb(), QColor(Qt::red).rgb());
    QVERIFY(child<QCheckBox>(dialog, "noStrokeCheckBox")->isHidden());
    QVERIFY(child<QCheckBox>(dialog, "noFillCheckBox")->isChecked());
    QVERIFY(child<QComboBox>(dialog, "endLineEndingComboBox")->isHidden());

    // The opacity of the pen is the opacity of the whole stroke, even without fill
    QSlider* opacitySlider = child<QSlider>(dialog, "opacitySlider");
    QVERIFY(opacitySlider->isEnabled());
    opacitySlider->setValue(50);
    child<PDFColorButton>(dialog, "strokeColorButton")->setColor(Qt::blue);
    child<QDoubleSpinBox>(dialog, "borderWidthSpinBox")->setValue(3.0);
    QComboBox* lineStyleComboBox = child<QComboBox>(dialog, "lineStyleComboBox");
    lineStyleComboBox->setCurrentIndex(lineStyleComboBox->findData(int(PDFAnnotationBorder::LineStyle::Dotted)));

    const PDFAnnotationProperties result = apply(annotations.document, annotations.ink, dialog);
    QCOMPARE(result.strokeColor.rgb(), QColor(Qt::blue).rgb());
    QCOMPARE(result.borderWidth, 3.0);
    QCOMPARE(result.lineStyle, PDFAnnotationBorder::LineStyle::Dotted);
    QCOMPARE(result.strokeOpacity, 0.5);
    QCOMPARE(result.fillOpacity, 0.5);
    QVERIFY(!result.fillColor.isValid());
}

void AnnotationPropertiesDialogTest::highlighterWindow()
{
    const Annotations annotations = createAnnotations();
    PDFAnnotationPropertiesDialog dialog(PDFAnnotationManipulator::getProperties(&annotations.document.getStorage(), annotations.highlighter), nullptr);
    QCOMPARE(dialog.windowTitle(), QString("Edit Highlighter Stroke"));

    // Only the color and the opacity
    QVERIFY(!child<PDFColorButton>(dialog, "strokeColorButton")->isHidden());
    QVERIFY(child<PDFColorButton>(dialog, "fillColorButton")->isHidden());
    QVERIFY(child<QDoubleSpinBox>(dialog, "borderWidthSpinBox")->isHidden());
    QVERIFY(child<QComboBox>(dialog, "lineStyleComboBox")->isHidden());
    QVERIFY(!child<QSlider>(dialog, "opacitySlider")->isHidden());

    child<PDFColorButton>(dialog, "strokeColorButton")->setColor(Qt::green);
    child<QSlider>(dialog, "opacitySlider")->setValue(60);
    const PDFAnnotationProperties result = apply(annotations.document, annotations.highlighter, dialog);
    QCOMPARE(result.strokeColor.rgb(), QColor(Qt::green).rgb());
    QCOMPARE(result.strokeOpacity, 0.6);
    QCOMPARE(result.borderWidth, 8.0);
}

QTEST_MAIN(AnnotationPropertiesDialogTest)

#include "tst_annotationpropertiesdialogtest.moc"
