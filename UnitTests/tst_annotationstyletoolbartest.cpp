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

#include "pdfannotationstyletoolbar.h"
#include "pdfannotationstyle.h"
#include "pdffontdialog.h"

#include <QtTest>
#include <QToolButton>
#include <QAction>
#include <QMenu>
#include <QSettings>
#include <QTimer>
#include <QApplication>
#include <QListWidget>

using namespace pdf;
using namespace pdfviewer;

class AnnotationStyleToolBarTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void disabledWithoutToolOrSelection();
    void colorChangesStyleOfActiveTool();
    void otherColorButtonIsCheckedForOtherColor();
    void fillAndPenWidth();
    void fillColorWithModifier();
    void backgroundOfInlineTextIsWhite();
    void itemsOfTheToolEnableActions();
    void deactivatedToolDisablesActions();
    void penWidthsFollowScaleOfTheTool();
    void pointersShowTheColor();
    void fontButtonSetsFontOfTheTool();
    void fontDialogChoosesFamilyAndSize();
    void alignmentButtonSetsAlignmentOfTheTool();
    void lineStyleButtonSetsLineStyleOfTheTool();

private:
    static QAction* action(PDFAnnotationStyleToolBar& toolBar, const QString& name) { return toolBar.findChild<QAction*>(name); }
    static PDFAnnotationStyle defaultStyle();
};

static constexpr const char* STYLE_ID = "UnitTestStyle";

PDFAnnotationStyle AnnotationStyleToolBarTest::defaultStyle()
{
    PDFAnnotationStyle style;
    style.strokeColor = Qt::blue;
    style.fillColor = QColor();
    style.penWidth = 1.0;
    return style;
}

void AnnotationStyleToolBarTest::initTestCase()
{
    // Separate settings, the settings of the user are not touched
    QCoreApplication::setOrganizationName("inkpage-unittests");
    QCoreApplication::setApplicationName("UnitTestsAnnotationStyleToolBar");
    cleanup();
}

void AnnotationStyleToolBarTest::cleanup()
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(), QCoreApplication::applicationName());
    settings.clear();
}

void AnnotationStyleToolBarTest::disabledWithoutToolOrSelection()
{
    PDFAnnotationStyleToolBar toolBar(nullptr);
    QVERIFY(!PDFAnnotationStyleHub::getInstance()->getActiveManager());
    QVERIFY(!action(toolBar, "actionStyleColor0")->isEnabled());
    QVERIFY(!action(toolBar, "actionStyleOtherColor")->isEnabled());
    QVERIFY(!action(toolBar, "actionStyleFill")->isEnabled());
    QVERIFY(!action(toolBar, "actionStyleWidth0")->isEnabled());
}

void AnnotationStyleToolBarTest::colorChangesStyleOfActiveTool()
{
    PDFAnnotationStyleToolBar toolBar(nullptr);
    PDFAnnotationStyleManager manager(nullptr, PDFAnnotationStyleManager::StrokeColor | PDFAnnotationStyleManager::FillColor | PDFAnnotationStyleManager::PenWidth, defaultStyle(), STYLE_ID);
    manager.activateStyle();
    QVERIFY(manager.isStyleActive());

    // The red color of the palette (7th color)
    QAction* red = action(toolBar, "actionStyleColor6");
    QVERIFY(red->isEnabled());
    QVERIFY(!red->isChecked());
    red->trigger();
    QCOMPARE(manager.getStyle().strokeColor, QColor(255, 0, 0));
    QVERIFY(red->isChecked());
    QVERIFY(!action(toolBar, "actionStyleColor0")->isChecked());

    // The style is stored, another tool with the same style id gets it
    QCOMPARE(PDFAnnotationStyleSettings::getStyle(STYLE_ID, defaultStyle()).strokeColor, QColor(255, 0, 0));

    manager.deactivateStyle();
}

void AnnotationStyleToolBarTest::otherColorButtonIsCheckedForOtherColor()
{
    PDFAnnotationStyleToolBar toolBar(nullptr);
    PDFAnnotationStyle style = defaultStyle();
    style.strokeColor = PDFAnnotationStyleToolBar::getPredefinedColors()[0];
    PDFAnnotationStyleManager manager(nullptr, PDFAnnotationStyleManager::StrokeColor, style, STYLE_ID);
    manager.activateStyle();

    // Black is a predefined color, there is no other color yet
    QAction* otherColor = action(toolBar, "actionStyleOtherColor");
    QVERIFY(otherColor->isCheckable());
    QVERIFY(!otherColor->isChecked());
    const QImage defaultIcon = otherColor->icon().pixmap(32, 32).toImage();

    // Another color checks the button and shows the color
    toolBar.applyColor(QColor(12, 34, 56));
    QVERIFY(otherColor->isChecked());
    const QImage otherColorIcon = otherColor->icon().pixmap(32, 32).toImage();
    QVERIFY(otherColorIcon != defaultIcon);
    for (int i = 0; i < PDFAnnotationStyleToolBar::COLOR_COUNT; ++i)
    {
        QVERIFY(!action(toolBar, QString("actionStyleColor%1").arg(i))->isChecked());
    }

    // A predefined color unchecks the button, which keeps the other color
    QAction* red = action(toolBar, "actionStyleColor6");
    red->trigger();
    QVERIFY(red->isChecked());
    QVERIFY(!otherColor->isChecked());
    QCOMPARE(otherColor->icon().pixmap(32, 32).toImage(), otherColorIcon);

    manager.deactivateStyle();
}

void AnnotationStyleToolBarTest::fillAndPenWidth()
{
    PDFAnnotationStyleToolBar toolBar(nullptr);
    PDFAnnotationStyleManager manager(nullptr, PDFAnnotationStyleManager::StrokeColor | PDFAnnotationStyleManager::FillColor | PDFAnnotationStyleManager::PenWidth, defaultStyle(), STYLE_ID);
    manager.activateStyle();

    // Fill is a light tint of the stroke color
    QAction* fill = action(toolBar, "actionStyleFill");
    QVERIFY(fill->isEnabled());
    QVERIFY(!fill->isChecked());
    fill->trigger();
    QCOMPARE(manager.getStyle().fillColor, PDFAnnotationStyleToolBar::getFillColor(Qt::blue));
    QVERIFY(fill->isChecked());

    // A new color changes the fill too
    action(toolBar, "actionStyleColor9")->trigger();
    QCOMPARE(manager.getStyle().strokeColor, QColor(255, 255, 0));
    QCOMPARE(manager.getStyle().fillColor, PDFAnnotationStyleToolBar::getFillColor(QColor(255, 255, 0)));

    fill->trigger();
    QVERIFY(!manager.getStyle().fillColor.isValid());
    QVERIFY(!fill->isChecked());

    // Pen widths
    QVERIFY(action(toolBar, "actionStyleWidth0")->isChecked());
    action(toolBar, "actionStyleWidth2")->trigger();
    QCOMPARE(manager.getStyle().penWidth, PDFAnnotationStyleToolBar::PEN_WIDTHS[2]);
    QVERIFY(action(toolBar, "actionStyleWidth2")->isChecked());
    QVERIFY(!action(toolBar, "actionStyleWidth0")->isChecked());

    manager.deactivateStyle();
}

void AnnotationStyleToolBarTest::backgroundOfInlineTextIsWhite()
{
    PDFAnnotationStyleToolBar toolBar(nullptr);
    PDFAnnotationStyle style = defaultStyle();
    style.strokeColor = Qt::black;
    PDFAnnotationStyleManager manager(nullptr, PDFAnnotationStyleManager::StrokeColor | PDFAnnotationStyleManager::FillColor | PDFAnnotationStyleManager::Font, style, STYLE_ID);
    manager.setDefaultFillColor(Qt::white);
    manager.activateStyle();

    // The fill is the background of the text, white (not a tint of the text color)
    QAction* fill = action(toolBar, "actionStyleFill");
    QCOMPARE(fill->shortcut(), QKeySequence("Ctrl+Shift+B"));
    QVERIFY(fill->isEnabled());
    fill->trigger();
    QCOMPARE(manager.getStyle().fillColor, QColor(Qt::white));

    // The color of the text does not change the background
    toolBar.applyColor(QColor(255, 0, 0));
    QCOMPARE(manager.getStyle().strokeColor, QColor(255, 0, 0));
    QCOMPARE(manager.getStyle().fillColor, QColor(Qt::white));

    // Without fill the background is transparent
    fill->trigger();
    QVERIFY(!manager.getStyle().fillColor.isValid());

    manager.deactivateStyle();
}

void AnnotationStyleToolBarTest::fillColorWithModifier()
{
    // Ctrl (or Shift) + click on a color sets the fill color of the shape tool, the
    // stroke color is kept; a plain click changes the stroke and keeps the chosen fill
    PDFAnnotationStyleToolBar toolBar(nullptr);
    toolBar.show();
    QVERIFY(QTest::qWaitForWindowExposed(&toolBar));
    PDFAnnotationStyleManager manager(nullptr, PDFAnnotationStyleManager::StrokeColor | PDFAnnotationStyleManager::FillColor | PDFAnnotationStyleManager::PenWidth, defaultStyle(), STYLE_ID);
    manager.activateStyle();
    const QColor stroke = manager.getStyle().strokeColor;

    QVERIFY(PDFAnnotationStyleToolBar::isFillColorModifier(Qt::ControlModifier));
    QVERIFY(PDFAnnotationStyleToolBar::isFillColorModifier(Qt::ShiftModifier));
    QVERIFY(!PDFAnnotationStyleToolBar::isFillColorModifier(Qt::AltModifier));
    QVERIFY(!PDFAnnotationStyleToolBar::isFillColorModifier(Qt::NoModifier));

    QAction* yellow = action(toolBar, "actionStyleColor9");
    QToolButton* yellowButton = qobject_cast<QToolButton*>(toolBar.widgetForAction(yellow));
    QVERIFY(yellowButton);
    QTest::mouseClick(yellowButton, Qt::LeftButton, Qt::ControlModifier);
    QCOMPARE(manager.getStyle().fillColor, QColor(255, 255, 0));
    QCOMPARE(manager.getStyle().strokeColor, stroke);
    QVERIFY(action(toolBar, "actionStyleFill")->isChecked());
    QVERIFY(!yellow->isChecked());

    // A plain click changes the stroke, the chosen fill is kept
    QAction* red = action(toolBar, "actionStyleColor6");
    QTest::mouseClick(qobject_cast<QToolButton*>(toolBar.widgetForAction(red)), Qt::LeftButton);
    QCOMPARE(manager.getStyle().strokeColor, red->data().value<QColor>());
    QCOMPARE(manager.getStyle().fillColor, QColor(255, 255, 0));
    QVERIFY(red->isChecked());

    // Shift works too
    QAction* green = action(toolBar, "actionStyleColor1");
    QTest::mouseClick(qobject_cast<QToolButton*>(toolBar.widgetForAction(green)), Qt::LeftButton, Qt::ShiftModifier);
    QCOMPARE(manager.getStyle().fillColor, green->data().value<QColor>());
    QCOMPARE(manager.getStyle().strokeColor, red->data().value<QColor>());

    // The fill button turns the fill off, then on again with the tint of the stroke
    action(toolBar, "actionStyleFill")->trigger();
    QVERIFY(!manager.getStyle().fillColor.isValid());
    action(toolBar, "actionStyleFill")->trigger();
    QCOMPARE(manager.getStyle().fillColor, PDFAnnotationStyleToolBar::getFillColor(red->data().value<QColor>()));
    manager.deactivateStyle();

    // A tool without fill gets the color as its stroke color
    PDFAnnotationStyleManager lineManager(nullptr, PDFAnnotationStyleManager::StrokeColor | PDFAnnotationStyleManager::PenWidth, defaultStyle(), QString(STYLE_ID) + "2");
    lineManager.activateStyle();
    toolBar.applyFillColor(QColor(255, 255, 0));
    QCOMPARE(lineManager.getStyle().strokeColor, QColor(255, 255, 0));
    QVERIFY(!lineManager.getStyle().fillColor.isValid());
    lineManager.deactivateStyle();
}

void AnnotationStyleToolBarTest::itemsOfTheToolEnableActions()
{
    PDFAnnotationStyleToolBar toolBar(nullptr);

    // A text markup tool has only a color
    PDFAnnotationStyleManager manager(nullptr, PDFAnnotationStyleManager::StrokeColor, defaultStyle(), STYLE_ID);
    manager.activateStyle();
    QVERIFY(action(toolBar, "actionStyleColor0")->isEnabled());
    QVERIFY(action(toolBar, "actionStyleOtherColor")->isEnabled());
    QVERIFY(!action(toolBar, "actionStyleFill")->isEnabled());
    QVERIFY(!action(toolBar, "actionStyleWidth1")->isEnabled());

    // The toolbar follows the active tool
    PDFAnnotationStyleManager freehandManager(nullptr, PDFAnnotationStyleManager::StrokeColor | PDFAnnotationStyleManager::PenWidth, defaultStyle(), QString(STYLE_ID) + "2");
    freehandManager.activateStyle();
    QVERIFY(!manager.isStyleActive());
    QVERIFY(action(toolBar, "actionStyleWidth1")->isEnabled());
    QVERIFY(!action(toolBar, "actionStyleFill")->isEnabled());

    freehandManager.deactivateStyle();
}

void AnnotationStyleToolBarTest::deactivatedToolDisablesActions()
{
    PDFAnnotationStyleToolBar toolBar(nullptr);
    {
        PDFAnnotationStyleManager manager(nullptr, PDFAnnotationStyleManager::StrokeColor, defaultStyle(), STYLE_ID);
        manager.activateStyle();
        QVERIFY(action(toolBar, "actionStyleColor0")->isEnabled());
    }

    // The destroyed manager is removed from the hub
    QVERIFY(!PDFAnnotationStyleHub::getInstance()->getActiveManager());
    QVERIFY(!action(toolBar, "actionStyleColor0")->isEnabled());
}

void AnnotationStyleToolBarTest::penWidthsFollowScaleOfTheTool()
{
    PDFAnnotationStyleToolBar toolBar(nullptr);

    // Highlighter: the predefined widths are multiplied by the scale of the tool
    PDFAnnotationStyle style = defaultStyle();
    style.penWidth = 10.0;
    PDFAnnotationStyleManager manager(nullptr, PDFAnnotationStyleManager::StrokeColor | PDFAnnotationStyleManager::PenWidth, style, STYLE_ID);
    manager.setPenWidthScale(5.0);
    manager.activateStyle();
    QVERIFY(action(toolBar, "actionStyleWidth1")->isChecked());
    QVERIFY(action(toolBar, "actionStyleWidth2")->toolTip().contains("20"));

    action(toolBar, "actionStyleWidth2")->trigger();
    QCOMPARE(manager.getStyle().penWidth, PDFAnnotationStyleToolBar::PEN_WIDTHS[2] * 5.0);
    QVERIFY(action(toolBar, "actionStyleWidth2")->isChecked());
    manager.deactivateStyle();

    // Without an active tool, the widths are the predefined widths
    QVERIFY(action(toolBar, "actionStyleWidth2")->toolTip().contains(QString::number(PDFAnnotationStyleToolBar::PEN_WIDTHS[2])));
}

void AnnotationStyleToolBarTest::pointersShowTheColor()
{
    auto centerColor = [](const QCursor& cursor)
    {
        const QImage image = cursor.pixmap().toImage();
        return image.pixelColor(cursor.hotSpot());
    };

    // The hot spot of the pointers is drawn in the color of the annotation
    QCOMPARE(centerColor(PDFAnnotationCursors::createPenCursor(Qt::red, 2.0)).rgb(), QColor(Qt::red).rgb());
    QCOMPARE(centerColor(PDFAnnotationCursors::createCrossCursor(Qt::blue)).rgb(), QColor(Qt::blue).rgb());

    const QColor highlight = centerColor(PDFAnnotationCursors::createHighlighterCursor(Qt::yellow));
    QVERIFY(highlight.red() > 200 && highlight.green() > 200 && highlight.blue() < 60);

    // A wider pen has a larger dot
    auto dotWidth = [](const QCursor& cursor)
    {
        const QImage image = cursor.pixmap().toImage();
        int count = 0;
        for (int x = 0; x < image.width(); ++x)
        {
            count += image.pixelColor(x, cursor.hotSpot().y()).alpha() > 0 ? 1 : 0;
        }
        return count;
    };
    QVERIFY(dotWidth(PDFAnnotationCursors::createPenCursor(Qt::black, 4.0)) > dotWidth(PDFAnnotationCursors::createPenCursor(Qt::black, 1.0)));
}

void AnnotationStyleToolBarTest::fontButtonSetsFontOfTheTool()
{
    PDFAnnotationStyleToolBar toolBar(nullptr);
    QAction* font = action(toolBar, "actionStyleFont");
    QVERIFY(font);
    QVERIFY(!font->isEnabled());

    // A tool without a font (a shape): the font cannot be set
    PDFAnnotationStyleManager shapeManager(nullptr, PDFAnnotationStyleManager::StrokeColor | PDFAnnotationStyleManager::PenWidth, defaultStyle(), STYLE_ID);
    shapeManager.activateStyle();
    QVERIFY(!font->isEnabled());
    shapeManager.deactivateStyle();

    // The inline text tool: the button shows its font
    PDFAnnotationStyle textStyle = defaultStyle();
    textStyle.fontFamily = "Helvetica";
    textStyle.fontSize = 10.0;
    PDFAnnotationStyleManager textManager(nullptr, PDFAnnotationStyleManager::StrokeColor | PDFAnnotationStyleManager::Font, textStyle, "UnitTestText");
    textManager.activateStyle();
    QVERIFY(font->isEnabled());
    QCOMPARE(font->text(), QString("Helvetica 10"));

    toolBar.applyFont("DejaVu Sans", 14.0);
    QCOMPARE(textManager.getStyle().fontFamily, QString("DejaVu Sans"));
    QCOMPARE(textManager.getStyle().fontSize, 14.0);
    QCOMPARE(font->text(), QString("DejaVu Sans 14"));

    // The font is stored with the style
    const PDFAnnotationStyle stored = PDFAnnotationStyleSettings::getStyle("UnitTestText", textStyle);
    QCOMPARE(stored.fontFamily, QString("DejaVu Sans"));
    QCOMPARE(stored.fontSize, 14.0);

    // The button opens the font window, its choice is applied
    QTimer::singleShot(0, [&]()
    {
        PDFFontDialog* dialog = qobject_cast<PDFFontDialog*>(QApplication::activeModalWidget());
        if (!dialog)
        {
            return;
        }

        QCOMPARE(dialog->getFontFamily(), QString("DejaVu Sans"));
        QCOMPARE(dialog->getFontSize(), 14.0);
        dialog->setFontFamily("Helvetica");
        dialog->setFontSize(18.0);
        dialog->accept();
    });
    font->trigger();
    QCOMPARE(textManager.getStyle().fontFamily, QString("Helvetica"));
    QCOMPARE(textManager.getStyle().fontSize, 18.0);

    textManager.deactivateStyle();
    QVERIFY(!font->isEnabled());
    QCOMPARE(font->text(), QString("Font"));
}

void AnnotationStyleToolBarTest::fontDialogChoosesFamilyAndSize()
{
    PDFFontDialog dialog(nullptr);
    const int familyCount = dialog.getVisibleFamilyCount();
    QVERIFY(familyCount > 0);

    // A family, which is not installed (a standard PDF font), is kept
    dialog.setFontFamily("NotInstalledFamily");
    QCOMPARE(dialog.getFontFamily(), QString("NotInstalledFamily"));

    // The search shows the matching families only, the first one is chosen
    dialog.setFilter("installedfam");
    QCOMPARE(dialog.getVisibleFamilyCount(), 1);
    QCOMPARE(dialog.getFontFamily(), QString("NotInstalledFamily"));
    dialog.setFilter("zzzz-no-such-family");
    QCOMPARE(dialog.getVisibleFamilyCount(), 0);
    dialog.setFilter(QString());
    QCOMPARE(dialog.getVisibleFamilyCount(), familyCount + 1);

    // The common sizes are offered, another size can be typed
    QListWidget* sizeList = dialog.findChild<QListWidget*>("fontSizeList");
    QVERIFY(sizeList);
    QCOMPARE(sizeList->count(), int(PDFFontDialog::COMMON_SIZES.size()));
    dialog.setFontSize(12.0);
    QCOMPARE(sizeList->currentItem()->text(), QString("12"));
    dialog.setFontSize(13.5);
    QCOMPARE(dialog.getFontSize(), 13.5);
}

void AnnotationStyleToolBarTest::alignmentButtonSetsAlignmentOfTheTool()
{
    PDFAnnotationStyleToolBar toolBar(nullptr);
    QAction* alignment = action(toolBar, "actionStyleAlignment");
    QAction* center = action(toolBar, "actionStyleAlignCenter");
    QVERIFY(alignment && center && action(toolBar, "actionStyleAlignLeft") && action(toolBar, "actionStyleAlignRight"));
    QVERIFY(alignment->menu());
    QVERIFY(!alignment->isEnabled());

    // A tool without a text: no alignment
    PDFAnnotationStyleManager shapeManager(nullptr, PDFAnnotationStyleManager::StrokeColor | PDFAnnotationStyleManager::PenWidth, defaultStyle(), STYLE_ID);
    shapeManager.activateStyle();
    QVERIFY(!alignment->isEnabled());
    shapeManager.deactivateStyle();

    // The inline text tool: left by default, the menu changes it, the choice is stored
    PDFAnnotationStyleManager textManager(nullptr, PDFAnnotationStyleManager::StrokeColor | PDFAnnotationStyleManager::Font, defaultStyle(), "UnitTestText");
    textManager.activateStyle();
    QVERIFY(alignment->isEnabled());
    QVERIFY(action(toolBar, "actionStyleAlignLeft")->isChecked());
    center->trigger();
    QCOMPARE(textManager.getStyle().textAlignment, int(Qt::AlignHCenter));
    QVERIFY(center->isChecked());
    QVERIFY(!action(toolBar, "actionStyleAlignLeft")->isChecked());
    QCOMPARE(PDFAnnotationStyleSettings::getStyle("UnitTestText", defaultStyle()).textAlignment, int(Qt::AlignHCenter));
    toolBar.applyAlignment(Qt::AlignRight);
    QCOMPARE(textManager.getStyle().textAlignment, int(Qt::AlignRight));
    textManager.deactivateStyle();
    QVERIFY(!alignment->isEnabled());
}

void AnnotationStyleToolBarTest::lineStyleButtonSetsLineStyleOfTheTool()
{
    PDFAnnotationStyleToolBar toolBar(nullptr);
    QAction* lineStyle = action(toolBar, "actionStyleLineStyle");
    QAction* dotted = action(toolBar, "actionStyleLineDotted");
    QVERIFY(lineStyle && dotted && action(toolBar, "actionStyleLineSolid") && action(toolBar, "actionStyleLineDashed") && action(toolBar, "actionStyleLineDashDotted"));
    QVERIFY(lineStyle->menu());
    QCOMPARE(lineStyle->menu()->actions().size(), 4);
    QVERIFY(!lineStyle->isEnabled());

    // A tool without line style (the highlighter, the inline text)
    PDFAnnotationStyleManager textManager(nullptr, PDFAnnotationStyleManager::StrokeColor | PDFAnnotationStyleManager::Font, defaultStyle(), "UnitTestText");
    textManager.activateStyle();
    QVERIFY(!lineStyle->isEnabled());
    textManager.deactivateStyle();

    // The pen: solid by default, the menu changes it, the choice is stored
    PDFAnnotationStyleManager penManager(nullptr, PDFAnnotationStyleManager::StrokeColor | PDFAnnotationStyleManager::PenWidth | PDFAnnotationStyleManager::LineStyle, defaultStyle(), STYLE_ID);
    penManager.activateStyle();
    QVERIFY(lineStyle->isEnabled());
    QVERIFY(action(toolBar, "actionStyleLineSolid")->isChecked());
    const QImage solidIcon = lineStyle->icon().pixmap(32, 32).toImage();
    dotted->trigger();
    QCOMPARE(penManager.getStyle().getLineStyle(), PDFAnnotationBorder::LineStyle::Dotted);
    QVERIFY(dotted->isChecked());
    QVERIFY(lineStyle->icon().pixmap(32, 32).toImage() != solidIcon);
    QCOMPARE(PDFAnnotationStyleSettings::getStyle(STYLE_ID, defaultStyle()).getLineStyle(), PDFAnnotationBorder::LineStyle::Dotted);
    toolBar.applyLineStyle(PDFAnnotationBorder::LineStyle::DashDotted);
    QCOMPARE(penManager.getStyle().getLineStyle(), PDFAnnotationBorder::LineStyle::DashDotted);
    penManager.deactivateStyle();
    QVERIFY(!lineStyle->isEnabled());

    // The dash patterns are recognized
    for (PDFAnnotationBorder::LineStyle style : { PDFAnnotationBorder::LineStyle::Solid, PDFAnnotationBorder::LineStyle::Dashed,
                                                 PDFAnnotationBorder::LineStyle::DashDotted, PDFAnnotationBorder::LineStyle::Dotted })
    {
        for (PDFReal width : { 0.5, 1.0, 4.0 })
        {
            QCOMPARE(PDFAnnotationBorder::getLineStyle(PDFAnnotationBorder::createDashPattern(style, width), width), style);
        }
    }
}

QTEST_MAIN(AnnotationStyleToolBarTest)

#include "tst_annotationstyletoolbartest.moc"
