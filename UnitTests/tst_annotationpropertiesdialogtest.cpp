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

private:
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
    QCOMPARE(dialog.windowTitle(), QString("Edit Annotation"));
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
}

QTEST_MAIN(AnnotationPropertiesDialogTest)

#include "tst_annotationpropertiesdialogtest.moc"
