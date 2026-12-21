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

#include "pdfeditormainwindow.h"
#include "pdfprogramcontroller.h"
#include "pdfdocumentbuilder.h"
#include "pdfdocumentwriter.h"
#include "pdfoutline.h"
#include "pdfpageorganizer.h"
#include "pdfsidebarwidget.h"
#include "pdfdrawwidget.h"
#include "pdfdrawspacecontroller.h"
#include "pdfcompiler.h"
#include "pdfoptionalcontent.h"
#include "pdftoolbarmanager.h"
#include "pdftoolbarssettingswidget.h"
#include "pdfocrquicksettingswidget.h"
#include "pdfactioncombobox.h"
#include "pdfwidgettool.h"
#include "pdfwidgetannotation.h"
#include "pdfannotationstyletoolbar.h"
#include "pdfviewersettings.h"
#include "pdffontdialog.h"
#include "pdfadvancedtools.h"
#include "pdfannotationstyle.h"
#include "pdfannotationpropertiesdialog.h"
#include "pdfannotationmanipulator.h"

#include <QtTest>
#include <QMenuBar>
#include <QAction>
#include <QSettings>
#include <QScrollBar>
#include <QWheelEvent>
#include <QFileInfo>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QToolBar>
#include <QToolButton>
#include <QWidgetAction>
#include <QDoubleSpinBox>
#include <QMenu>
#include <QLabel>
#include <QLayout>
#include <QSpinBox>
#include <QDockWidget>
#include <QFileDialog>
#include <QLineEdit>
#include <QTimer>
#include <QComboBox>
#include <QDialog>
#include <QColorDialog>
#include <QTextEdit>
#include <QPlainTextEdit>
#include <QDir>
#include <QMessageBox>
#include <QDialogButtonBox>
#include <QCheckBox>
#include <QCompleter>
#include <QPdfWriter>
#include <QPainter>
#include <QClipboard>
#include <QPageSize>
#include <QListWidget>
#include <QTreeView>
#include <QPushButton>

#include <memory>
#include <functional>

using namespace pdfviewer;

/// Tests of the main window of inkpage: its menus, toolbars and status bar
class EditorMainWindowTest : public QObject
{
    Q_OBJECT

public:
    static void initMain()
    {
        if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM"))
        {
            qputenv("QT_QPA_PLATFORM", "offscreen");
        }
    }

private slots:
    void initTestCase();
    void statusBarVisibilityIsRemembered();
    void zoomIsInStatusBar();
    void navigationToolBar();
    void navigationIsInStatusBar();
    void sidebarTitleBar();
    void stickyNoteIsInInsertToolBar();
    void shapesAreGroupedInInsertToolBar();
    void erasersAreGroupedInInsertToolBar();
    void textSelectionToolsAreGrouped();
    void textMarkupToolsAreGrouped();
    void lineStyleOfNewStrokes();
    void inlineTextFontAndAlignmentInOptions();
    void annotationWindowIsOneUndoStep();
    void thumbnailMenuAddsOutlineItem();
    void customizedToolBarsAreRestored();
    void toolBarsPageOfOptions();
    void ocrActionsInEditMenu();
    void pageBackgrounds();
    void layersPage();
    void openFromMenu();
    void findText();
    void wheelChangesPageSmoothly();
    void handToolMovesPages();
    void dragWithoutToolDoesNotMovePages();
    void reopensOnLastPageRead();
    void automaticDocumentRefresh();
    void inlineTextColor();
    void searchField();
    void findActionWithoutMnemonics();
    void sidebarPageKeptByModification();
    void authorNameUpgrade();
    void ocrQuickSettingsWidget();
    void ocrPageOfOptions();

private:
    static QSettings settings();

    QTemporaryDir m_settingsDirectory;
};

QSettings EditorMainWindowTest::settings()
{
    return QSettings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(), QCoreApplication::applicationName());
}

void EditorMainWindowTest::initTestCase()
{
    // Separate settings, the settings of the user are not touched
    QVERIFY(m_settingsDirectory.isValid());
    QCoreApplication::setOrganizationName("inkpage-unittests");
    QCoreApplication::setApplicationName("UnitTestsEditorMainWindow");
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDirectory.path());

    // No plugin is loaded: a plugin is a single instance in the process, it supports
    // only one main window (the tests create several windows)
    QSettings pluginSettings = settings();
    pluginSettings.setValue("Plugins/EnabledPlugins", QStringList());
}

void EditorMainWindowTest::statusBarVisibilityIsRemembered()
{
    {
        PDFEditorMainWindow window;
        QAction* action = window.findChild<QAction*>("actionStatusBar");
        QVERIFY(action);
        QVERIFY(action->isCheckable());
        QVERIFY(action->isChecked());
        QVERIFY(!window.statusBar()->isHidden());

        action->trigger();
        QVERIFY(window.statusBar()->isHidden());
        QCOMPARE(settings().value("statusBarVisible").toBool(), false);
    }

    // A new window starts with the status bar hidden
    {
        PDFEditorMainWindow window;
        QAction* action = window.findChild<QAction*>("actionStatusBar");
        QVERIFY(!action->isChecked());
        QVERIFY(window.statusBar()->isHidden());
        action->trigger();
        QVERIFY(!window.statusBar()->isHidden());
    }
    QCOMPARE(settings().value("statusBarVisible").toBool(), true);
}

void EditorMainWindowTest::zoomIsInStatusBar()
{
    PDFEditorMainWindow window;
    QWidget* zoomWidget = window.statusBar()->findChild<QWidget*>("statusBarZoomWidget");
    QVERIFY(zoomWidget);
    QVERIFY(zoomWidget->findChild<QDoubleSpinBox*>("pageZoomSpinBox"));

    QStringList zoomActions;
    for (QToolButton* button : zoomWidget->findChildren<QToolButton*>())
    {
        zoomActions << button->defaultAction()->objectName();
    }
    QCOMPARE(zoomActions, (QStringList{ "actionZoom_Out", "actionZoom_In", "actionFitPage", "actionFitWidth", "actionFitHeight" }));

    // The zoom is not in the main toolbar any more
    QToolBar* mainToolBar = window.findChild<QToolBar*>("mainToolBar");
    QVERIFY(mainToolBar);
    for (const QString& name : zoomActions)
    {
        QAction* action = window.findChild<QAction*>(name);
        QVERIFY(action);
        QVERIFY(!mainToolBar->actions().contains(action));
    }
}

void EditorMainWindowTest::navigationToolBar()
{
    PDFEditorMainWindow window;
    QToolBar* navigationToolBar = window.findChild<QToolBar*>("NavigationToolBar");
    QVERIFY(navigationToolBar);
    QCOMPARE(window.toolBarArea(navigationToolBar), Qt::TopToolBarArea);

    QStringList names;
    for (QAction* action : navigationToolBar->actions())
    {
        if (QWidget* widget = navigationToolBar->widgetForAction(action); widget && !qobject_cast<QToolButton*>(widget))
        {
            names << widget->objectName();
        }
        else
        {
            names << action->objectName();
        }
    }
    QCOMPARE(names, (QStringList{ "actionGoToDocumentStart", "actionGoToPreviousPage", "pageNumberSpinBox", "pageNumberLabel", "actionGoToNextPage", "actionGoToDocumentEnd", QString(), "actionHandTool" }));

    // On the first row, after the main toolbar (the Pages toolbar starts the second row)
    QToolBar* mainToolBar = window.findChild<QToolBar*>("mainToolBar");
    QToolBar* pagesToolBar = window.findChild<QToolBar*>("PagesToolBar");
    QVERIFY(!window.toolBarBreak(navigationToolBar));
    QVERIFY(window.toolBarBreak(pagesToolBar));
    QVERIFY(!mainToolBar->actions().contains(window.findChild<QAction*>("actionGoToNextPage")));
}

void EditorMainWindowTest::navigationIsInStatusBar()
{
    PDFEditorMainWindow window;
    QWidget* navigationWidget = window.statusBar()->findChild<QWidget*>("statusBarNavigationWidget");
    QVERIFY(navigationWidget);
    QLineEdit* pageEdit = navigationWidget->findChild<QLineEdit*>("statusBarPageEdit");
    QLabel* pageCountLabel = navigationWidget->findChild<QLabel*>("statusBarPageCountLabel");
    QLabel* messageLabel = navigationWidget->findChild<QLabel*>("statusBarMessageLabel");
    QVERIFY(pageEdit && pageCountLabel && messageLabel);

    // The page number between the document start and end, then the messages
    QStringList names;
    for (int i = 0; i < navigationWidget->layout()->count(); ++i)
    {
        QWidget* widget = navigationWidget->layout()->itemAt(i)->widget();
        QVERIFY(widget);
        QToolButton* button = qobject_cast<QToolButton*>(widget);
        names << (button ? button->defaultAction()->objectName() : widget->objectName());
    }
    QCOMPARE(names, (QStringList{ "actionGoToDocumentStart", "statusBarPageEdit", "statusBarPageCountLabel", "actionGoToDocumentEnd", "statusBarMessageLabel" }));
    QVERIFY(!pageEdit->isEnabled());
    QVERIFY(pageCountLabel->text().isEmpty());

    // At the left, the zoom is at the right
    window.resize(1000, 700);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QWidget* zoomWidget = window.statusBar()->findChild<QWidget*>("statusBarZoomWidget");
    QVERIFY(zoomWidget);
    QVERIFY(navigationWidget->x() < 20);
    QVERIFY(navigationWidget->geometry().right() < zoomWidget->x());

    // The navigation stays visible while a message is shown, a long one does not enlarge the window
    window.statusBar()->showMessage(QString("message ").repeated(200));
    QCoreApplication::processEvents();
    QVERIFY(pageEdit->isVisible());
    QVERIFY(messageLabel->isVisible());
    QVERIFY(messageLabel->width() > 100);
    QCOMPARE(messageLabel->text(), window.statusBar()->currentMessage());
    QCOMPARE(window.width(), 1000);
    window.statusBar()->clearMessage();
    QVERIFY(messageLabel->text().isEmpty());

    // Current page and page count of a document with three pages
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fileName = directory.filePath("pages.pdf");
    {
        pdf::PDFDocumentBuilder builder;
        for (int i = 0; i < 3; ++i)
        {
            builder.appendPage(QRectF(0, 0, 595, 842));
        }
        const pdf::PDFDocument document = builder.build();
        pdf::PDFDocumentWriter writer(nullptr);
        QVERIFY(writer.write(fileName, &document, false));
    }
    PDFProgramController* controller = window.getProgramController();
    controller->openDocument(fileName);
    QTRY_VERIFY(controller->getDocument());
    QSpinBox* toolBarSpinBox = window.findChild<QSpinBox*>("pageNumberSpinBox");
    QTRY_VERIFY(pageEdit->isEnabled());
    QCOMPARE(pageEdit->text(), QString("1"));
    QCOMPARE(pageCountLabel->text().trimmed(), QString("of 3"));
    window.findChild<QAction*>("actionGoToDocumentEnd")->trigger();
    QTRY_COMPARE(pageEdit->text(), QString("3"));

    // A page entered in the status bar is shown, and the navigation toolbar follows
    pageEdit->setText("2");
    QTest::keyClick(pageEdit, Qt::Key_Return);
    QTRY_COMPARE(toolBarSpinBox->value(), 2);
    QCOMPARE(pageEdit->text(), QString("2"));

    // A number out of range is limited, another text is replaced by the current page
    pageEdit->setText("50");
    QTest::keyClick(pageEdit, Qt::Key_Return);
    QTRY_COMPARE(toolBarSpinBox->value(), 3);
    pageEdit->setText("x");
    QTest::keyClick(pageEdit, Qt::Key_Return);
    QCOMPARE(pageEdit->text(), QString("3"));

    // Closed before its destruction, as in the application (the window is active)
    window.close();
}

void EditorMainWindowTest::sidebarTitleBar()
{
    PDFEditorMainWindow window;
    QDockWidget* sidebar = window.findChild<QDockWidget*>("SidebarDockWidget");
    QVERIFY(sidebar);
    QWidget* titleBar = sidebar->titleBarWidget();
    QVERIFY(titleBar);
    QCOMPARE(titleBar->objectName(), QString("SidebarTitleBar"));

    // Collapse button, then float and close (the page navigation is in the status bar)
    QStringList names;
    for (int i = 0; i < titleBar->layout()->count(); ++i)
    {
        if (QWidget* widget = titleBar->layout()->itemAt(i)->widget())
        {
            QToolButton* button = qobject_cast<QToolButton*>(widget);
            names << (button ? button->defaultAction()->objectName() : widget->objectName());
        }
    }
    QCOMPARE(names, (QStringList{ "actionSidebarCollapse", "actionSidebarFloat", "actionSidebarClose" }));

    // Each button of the title bar and of the pages of the sidebar has a help text
    for (QToolButton* button : sidebar->findChildren<QToolButton*>())
    {
        if (button->isVisibleTo(sidebar) || button->objectName().endsWith("Button"))
        {
            QVERIFY2(!button->toolTip().isEmpty(), qPrintable(button->objectName()));
        }
    }
    for (const char* name : { "outlineButton", "thumbnailsButton", "optionalContentButton", "attachmentsButton", "signaturesButton", "notesButton" })
    {
        QToolButton* button = sidebar->findChild<QToolButton*>(name);
        QVERIFY2(button, name);
        QVERIFY2(button->toolTip().startsWith(button->text() + " - "), name);
    }

    // The buttons of the title bar replace the float and close buttons of the dock widget
    window.show();
    sidebar->show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    titleBar->findChild<QAction*>("actionSidebarFloat")->trigger();
    QVERIFY(sidebar->isFloating());
    titleBar->findChild<QAction*>("actionSidebarFloat")->trigger();
    QVERIFY(!sidebar->isFloating());
    titleBar->findChild<QAction*>("actionSidebarClose")->trigger();
    QVERIFY(!sidebar->isVisible());

    // The thumbnails need a document with a page
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fileName = directory.filePath("page.pdf");
    {
        pdf::PDFDocumentBuilder builder;
        builder.appendPage(QRectF(0, 0, 595, 842));
        const pdf::PDFDocument document = builder.build();
        pdf::PDFDocumentWriter writer(nullptr);
        QVERIFY(writer.write(fileName, &document, false));
    }
    window.getProgramController()->openDocument(fileName);
    QTRY_VERIFY(window.getProgramController()->getDocument());

    // The collapsed sidebar shows the buttons of its pages only
    PDFSidebarWidget* sidebarWidget = window.findChild<PDFSidebarWidget*>();
    sidebar->show();
    window.resize(1000, 700);
    QCoreApplication::processEvents();
    const int expandedWidth = sidebar->width();
    QAction* collapseAction = titleBar->findChild<QAction*>("actionSidebarCollapse");
    QVERIFY(collapseAction);
    collapseAction->trigger();
    QVERIFY(sidebarWidget->isCollapsed());
    QTRY_COMPARE(sidebar->width(), sidebarWidget->getPageButtonsWidth());
    QVERIFY(sidebar->width() < expandedWidth);

    // The collapse button is above the buttons of the pages, with their width
    QToolButton* collapseButton = titleBar->findChild<QToolButton*>("sidebarCollapseButton");
    QWidget* pageButtons = sidebarWidget->findChild<QWidget*>("scrollArea");
    QVERIFY(collapseButton && pageButtons);
    auto checkCollapseButton = [&]()
    {
        const QRect buttonRect(collapseButton->mapToGlobal(QPoint(0, 0)), collapseButton->size());
        const QRect columnRect(pageButtons->mapToGlobal(QPoint(0, 0)), pageButtons->size());
        QCOMPARE(buttonRect.width(), columnRect.width());
        QCOMPARE(buttonRect.left(), columnRect.left());
    };
    checkCollapseButton();

    // A new window is collapsed too
    {
        PDFEditorMainWindow otherWindow;
        QVERIFY(otherWindow.findChild<PDFSidebarWidget*>()->isCollapsed());
    }

    // A click on the button of a page expands it, with its former width
    QToolButton* thumbnailsButton = sidebarWidget->findChild<QToolButton*>("thumbnailsButton");
    QVERIFY(thumbnailsButton);
    thumbnailsButton->click();
    QVERIFY(!sidebarWidget->isCollapsed());
    QCOMPARE(sidebarWidget->getCurrentPage(), PDFSidebarWidget::Thumbnails);
    QTRY_COMPARE(sidebar->width(), expandedWidth);
    checkCollapseButton();

    // Closed before its destruction, as in the application (the window is active)
    window.close();
}

void EditorMainWindowTest::shapesAreGroupedInInsertToolBar()
{
    settings().remove("insertShapeButtonAction");
    PDFEditorMainWindow window;
    QToolBar* insertToolBar = window.findChild<QToolBar*>("InsertToolBar");
    QVERIFY(insertToolBar);

    // One button for the shapes, the shapes are in its menu
    const QStringList shapes = { "actionCreateStraightLine", "actionCreateArrow", "actionCreateDoubleArrow", "actionCreatePolyline", "actionCreateRectangle", "actionCreatePolygon", "actionCreateEllipse" };
    QStringList layout = PDFToolBarManager::getLayout(insertToolBar);
    QVERIFY(layout.contains("widgetShapes"));
    for (const QString& shape : shapes)
    {
        QVERIFY2(!layout.contains(shape), qPrintable(shape));
    }
    QToolButton* shapeButton = insertToolBar->findChild<QToolButton*>("insertShapeButton");
    QVERIFY(shapeButton);
    QCOMPARE(shapeButton->popupMode(), QToolButton::MenuButtonPopup);
    QStringList menuShapes;
    for (QAction* action : shapeButton->menu()->actions())
    {
        menuShapes << action->objectName();
    }
    QCOMPARE(menuShapes, shapes);
    QCOMPARE(shapeButton->defaultAction()->objectName(), shapes.front());

    // The button shows the last used shape
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fileName = directory.filePath("page.pdf");
    {
        pdf::PDFDocumentBuilder builder;
        builder.appendPage(QRectF(0, 0, 595, 842));
        const pdf::PDFDocument document = builder.build();
        pdf::PDFDocumentWriter writer(nullptr);
        QVERIFY(writer.write(fileName, &document, false));
    }
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.getProgramController()->openDocument(fileName);
    QTRY_VERIFY(window.findChild<QAction*>("actionCreateEllipse")->isEnabled());
    window.findChild<QAction*>("actionCreateEllipse")->trigger();
    QVERIFY(window.findChild<QAction*>("actionCreateEllipse")->isChecked());
    QCOMPARE(shapeButton->defaultAction()->objectName(), QString("actionCreateEllipse"));
    window.findChild<QAction*>("actionCreatePolyline")->trigger();
    QCOMPARE(shapeButton->defaultAction()->objectName(), QString("actionCreatePolyline"));
    QVERIFY(shapeButton->isChecked());
    window.close();

    // The last used shape is shown after a restart
    PDFEditorMainWindow otherWindow;
    QToolButton* otherShapeButton = otherWindow.findChild<QToolButton*>("insertShapeButton");
    QVERIFY(otherShapeButton);
    QCOMPARE(otherShapeButton->defaultAction()->objectName(), QString("actionCreatePolyline"));
}

void EditorMainWindowTest::erasersAreGroupedInInsertToolBar()
{
    const QStringList erasers = { "actionEraser", "actionStrokeEraser", "actionDeleteAnnotation" };
    for (const QString& lastEraser : erasers)
    {
        // The button shows the eraser used last time
        QSettings toolSettings = settings();
        toolSettings.setValue("insertEraserButtonAction", lastEraser);
        toolSettings.sync();

        PDFEditorMainWindow window;
        QToolBar* insertToolBar = window.findChild<QToolBar*>("InsertToolBar");
        QVERIFY(insertToolBar);
        const QStringList layout = PDFToolBarManager::getLayout(insertToolBar);
        QVERIFY(layout.contains("widgetErasers"));
        QVERIFY(!layout.contains("actionEraser"));
        QVERIFY(!layout.contains("actionStrokeEraser"));
        QVERIFY(!layout.contains("actionDeleteAnnotation"));

        QToolButton* eraserButton = insertToolBar->findChild<QToolButton*>("insertEraserButton");
        QVERIFY(eraserButton);
        QCOMPARE(eraserButton->popupMode(), QToolButton::MenuButtonPopup);
        QStringList menuErasers;
        for (QAction* action : eraserButton->menu()->actions())
        {
            menuErasers << action->objectName();
        }
        QCOMPARE(menuErasers, erasers);
        QCOMPARE(eraserButton->defaultAction()->objectName(), lastEraser);
    }
    settings().remove("insertEraserButtonAction");
}

void EditorMainWindowTest::inlineTextFontAndAlignmentInOptions()
{
    // A stored style of the inline text (a color chosen in the style toolbar)
    pdf::PDFAnnotationStyle storedStyle = pdf::PDFCreateFreeTextTool::createDefaultStyle();
    storedStyle.strokeColor = Qt::darkGreen;
    pdf::PDFAnnotationStyleSettings::setStyle(pdf::PDFAnnotationStyleSettings::STYLE_INLINE_TEXT, storedStyle);

    PDFEditorMainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QString fontButtonText;
    QString alignmentText;
    QTimer::singleShot(500, [&]()
    {
        QDialog* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        QPushButton* fontButton = dialog ? dialog->findChild<QPushButton*>("inlineTextFontButton") : nullptr;
        QComboBox* alignment = dialog ? dialog->findChild<QComboBox*>("inlineTextAlignmentComboBox") : nullptr;
        if (!fontButton || !alignment)
        {
            if (dialog)
            {
                dialog->reject();
            }
            return;
        }

        fontButtonText = fontButton->text();
        alignmentText = alignment->currentText();

        // The font window of the style toolbar: Times 16
        QTimer::singleShot(300, [&]()
        {
            if (pdf::PDFFontDialog* fontDialog = qobject_cast<pdf::PDFFontDialog*>(QApplication::activeModalWidget()))
            {
                fontDialog->setFontFamily("Times");
                fontDialog->setFontSize(16.0);
                fontDialog->accept();
            }
        });
        fontButton->click();
        fontButtonText += " -> " + fontButton->text();

        alignment->setCurrentIndex(alignment->findData(int(Qt::AlignHCenter)));
        dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    window.findChild<QAction*>("actionOptions")->trigger();

    // Shown, changed and stored (the color is kept)
    QCOMPARE(fontButtonText, QString("Helvetica 10 -> Times 16"));
    QCOMPARE(alignmentText, QString("Left"));
    const pdf::PDFAnnotationStyle style = pdf::PDFAnnotationStyleSettings::getStyle(pdf::PDFAnnotationStyleSettings::STYLE_INLINE_TEXT, pdf::PDFCreateFreeTextTool::createDefaultStyle());
    QCOMPARE(style.fontFamily, QString("Times"));
    QCOMPARE(style.fontSize, 16.0);
    QCOMPARE(style.textAlignment, int(Qt::AlignHCenter));
    QCOMPARE(style.strokeColor, QColor(Qt::darkGreen));

    // The inline text tool uses it, the style toolbar shows it
    QAction* inlineText = window.findChild<QAction*>("actionInlineText");
    QVERIFY(inlineText);
    inlineText->setEnabled(true);
    inlineText->trigger();
    QAction* fontAction = window.findChild<QAction*>("actionStyleFont");
    QVERIFY(fontAction);
    QCOMPARE(fontAction->text(), QString("Times 16"));
    QVERIFY(window.findChild<QAction*>("actionStyleAlignCenter")->isChecked());
    inlineText->trigger();

    pdf::PDFAnnotationStyleSettings::setStyle(pdf::PDFAnnotationStyleSettings::STYLE_INLINE_TEXT, pdf::PDFCreateFreeTextTool::createDefaultStyle());
}

void EditorMainWindowTest::lineStyleOfNewStrokes()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fileName = directory.filePath("pages.pdf");
    {
        pdf::PDFDocumentBuilder builder;
        builder.appendPage(QRectF(0, 0, 595, 842));
        const pdf::PDFDocument document = builder.build();
        pdf::PDFDocumentWriter writer(nullptr);
        QVERIFY(writer.write(fileName, &document, false));
    }

    PDFEditorMainWindow window;
    window.resize(1000, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    PDFProgramController* controller = window.getProgramController();
    controller->openDocument(fileName);
    QTRY_VERIFY(controller->getDocument());

    QAction* pen = window.findChild<QAction*>("actionCreateFreehandCurve");
    QAction* dashed = window.findChild<QAction*>("actionStyleLineDashed");
    QAction* lineStyle = window.findChild<QAction*>("actionStyleLineStyle");
    QVERIFY(pen && dashed && lineStyle);
    pen->trigger();
    QVERIFY(pen->isChecked());
    QVERIFY(lineStyle->isEnabled());
    dashed->trigger();
    QVERIFY(dashed->isChecked());

    // A stroke drawn with the pen is dashed (the pattern of its width)
    QWidget* pageWidget = controller->getPdfWidget()->getDrawWidget()->getWidget();
    const QPoint start = pageWidget->rect().center() - QPoint(100, 0);
    QTest::mouseMove(pageWidget, start);
    QTest::mousePress(pageWidget, Qt::LeftButton, Qt::NoModifier, start);
    for (int i = 1; i <= 10; ++i)
    {
        QTest::mouseMove(pageWidget, start + QPoint(20 * i, (i % 2) * 5));
    }
    QTest::mouseRelease(pageWidget, Qt::LeftButton, Qt::NoModifier, start + QPoint(200, 0));

    const pdf::PDFDocument* document = controller->getDocument();
    const std::vector<pdf::PDFObjectReference> annotations = document->getCatalog()->getPage(0)->getAnnotations();
    QCOMPARE(annotations.size(), size_t(1));
    const pdf::PDFAnnotationPtr annotation = pdf::PDFAnnotation::parse(&document->getStorage(), annotations.front());
    QVERIFY(annotation);
    QCOMPARE(annotation->getBorder().getLineStyle(), pdf::PDFAnnotationBorder::LineStyle::Dashed);
    QVERIFY(annotation->getBorder().getDashPattern() == pdf::PDFAnnotationBorder::createDashPattern(pdf::PDFAnnotationBorder::LineStyle::Dashed, annotation->getBorder().getWidth()));

    // The next strokes are solid again, when the solid line is chosen
    QAction* solid = window.findChild<QAction*>("actionStyleLineSolid");
    QVERIFY(solid);
    solid->trigger();
    pen->trigger();
}

void EditorMainWindowTest::textMarkupToolsAreGrouped()
{
    const QStringList tools = { "actionCreateTextHighlight", "actionCreateTextUnderline", "actionCreateTextStrikeout", "actionCreateTextSquiggly" };
    settings().remove("textMarkupButtonAction");
    {
        // One button for the four text markups, the highlight by default
        PDFEditorMainWindow window;
        QToolBar* mainToolBar = window.findChild<QToolBar*>("mainToolBar");
        QVERIFY(mainToolBar);
        const QStringList layout = PDFToolBarManager::getLayout(mainToolBar);
        QVERIFY(layout.contains("widgetTextMarkup"));
        for (const QString& tool : tools)
        {
            QVERIFY2(!layout.contains(tool), qPrintable(tool));
        }

        QToolButton* textMarkupButton = mainToolBar->findChild<QToolButton*>("textMarkupButton");
        QVERIFY(textMarkupButton);
        QCOMPARE(textMarkupButton->popupMode(), QToolButton::MenuButtonPopup);
        QStringList menuTools;
        for (QAction* action : textMarkupButton->menu()->actions())
        {
            menuTools << action->objectName();
        }
        QCOMPARE(menuTools, tools);
        QCOMPARE(textMarkupButton->defaultAction()->objectName(), tools.front());

        // The used markup is shown by the button (the tools are enabled with a document)
        QAction* strikeout = window.findChild<QAction*>("actionCreateTextStrikeout");
        QVERIFY(strikeout);
        strikeout->actionGroup()->setEnabled(true);
        strikeout->setEnabled(true);
        strikeout->trigger();
        QCOMPARE(textMarkupButton->defaultAction(), strikeout);
        if (strikeout->isChecked())
        {
            strikeout->trigger();
        }
    }

    {
        // ...also after a restart
        PDFEditorMainWindow window;
        QToolButton* textMarkupButton = window.findChild<QToolButton*>("textMarkupButton");
        QVERIFY(textMarkupButton);
        QCOMPARE(textMarkupButton->defaultAction()->objectName(), QString("actionCreateTextStrikeout"));
    }
    settings().remove("textMarkupButtonAction");
}

void EditorMainWindowTest::textSelectionToolsAreGrouped()
{
    settings().remove("selectTextButtonAction");
    PDFEditorMainWindow window;
    QToolBar* mainToolBar = window.findChild<QToolBar*>("mainToolBar");
    QVERIFY(mainToolBar);

    // One button for the text selection tools of the Edit menu
    const QStringList tools = { "actionSelectText", "actionSelectTextRectangle", "actionSelectTable" };
    const QStringList layout = PDFToolBarManager::getLayout(mainToolBar);
    QVERIFY(layout.contains("widgetSelectText"));
    for (const QString& tool : tools)
    {
        QVERIFY2(!layout.contains(tool), qPrintable(tool));
    }
    QToolButton* selectTextButton = mainToolBar->findChild<QToolButton*>("selectTextButton");
    QVERIFY(selectTextButton);
    QStringList menuTools;
    for (QAction* action : selectTextButton->menu()->actions())
    {
        menuTools << action->objectName();
    }
    QCOMPARE(menuTools, tools);
    QCOMPARE(selectTextButton->defaultAction()->objectName(), tools.front());

    QMenu* editMenu = window.findChild<QMenu*>("menuEdit");
    QVERIFY(editMenu);
    QStringList editActions;
    for (QAction* action : editMenu->actions())
    {
        editActions << action->objectName();
    }
    QVERIFY(editActions.indexOf("actionSelectTextRectangle") == editActions.indexOf("actionSelectText") + 1);

    // The text in a rectangle is selected and copied, one line of the text for each line
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fileName = directory.filePath("text.pdf");
    {
        pdf::PDFDocumentBuilder builder;
        const pdf::PDFObjectReference page = builder.appendPage(QRectF(0, 0, 595, 842));
        pdf::PDFPageContentStreamBuilder contentBuilder(&builder);
        QPainter* painter = contentBuilder.begin(page);
        QFont font("DejaVu Sans");
        font.setPixelSize(20);
        painter->setFont(font);
        painter->drawText(QPointF(100, 100), "Left1        Right1");
        painter->drawText(QPointF(100, 140), "Left2        Right2");
        contentBuilder.end(painter);
        const pdf::PDFDocument document = builder.build();
        pdf::PDFDocumentWriter writer(nullptr);
        QVERIFY(writer.write(fileName, &document, false));
    }
    window.resize(1000, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    PDFProgramController* controller = window.getProgramController();
    controller->openDocument(fileName);
    QAction* rectangleAction = window.findChild<QAction*>("actionSelectTextRectangle");
    QTRY_VERIFY(rectangleAction->isEnabled());
    rectangleAction->trigger();
    QVERIFY(rectangleAction->isChecked());
    QCOMPARE(selectTextButton->defaultAction(), rectangleAction);

    // Rectangle around the left column (the text is at the top of the page)
    pdf::PDFDrawWidgetProxy* proxy = controller->getPdfWidget()->getDrawWidgetProxy();
    QWidget* pageWidget = controller->getPdfWidget()->getDrawWidget()->getWidget();
    QTRY_VERIFY(!proxy->getSnapshot().items.empty());
    QTRY_VERIFY(proxy->getTextLayoutCompiler()->isTextLayoutReady());
    const QTransform pageToDevice = proxy->getSnapshot().items.front().pageToDeviceMatrix;
    const QPoint start = pageToDevice.map(QPointF(90, 780)).toPoint();
    const QPoint end = pageToDevice.map(QPointF(170, 680)).toPoint();
    QTest::mouseMove(pageWidget, start);
    QTest::mousePress(pageWidget, Qt::LeftButton, Qt::NoModifier, start);
    QTest::mouseMove(pageWidget, (start + end) / 2);
    QTest::mouseMove(pageWidget, end);
    QTest::mouseRelease(pageWidget, Qt::LeftButton, Qt::NoModifier, end);

    QAction* copyTextAction = window.findChild<QAction*>("actionCopyText");
    QTRY_VERIFY(copyTextAction->isEnabled());
    QApplication::clipboard()->clear();
    copyTextAction->trigger();
    QCOMPARE(QApplication::clipboard()->text(), QString("Left1\nLeft2"));

    // The linear selection still selects the text flow
    window.findChild<QAction*>("actionSelectText")->trigger();
    QCOMPARE(selectTextButton->defaultAction()->objectName(), QString("actionSelectText"));
    window.close();
}

void EditorMainWindowTest::stickyNoteIsInInsertToolBar()
{
    PDFEditorMainWindow window;
    QToolBar* insertToolBar = window.findChild<QToolBar*>("InsertToolBar");
    QVERIFY(insertToolBar);

    // Inline text, Image, then the sticky note button
    const QList<QAction*> actions = insertToolBar->actions();
    QVERIFY(actions.size() > 3);
    QCOMPARE(actions[0]->objectName(), QString("actionInlineText"));
    QCOMPARE(actions[1]->objectName(), QString("actionCreateImage"));
    QToolButton* stickyNoteButton = qobject_cast<QToolButton*>(insertToolBar->widgetForAction(actions[2]));
    QVERIFY(stickyNoteButton);
    QCOMPARE(stickyNoteButton->objectName(), QString("insertStickyNoteButton"));
    QVERIFY(stickyNoteButton->defaultAction()->objectName().startsWith("actionStickyNote"));

    QToolBar* mainToolBar = window.findChild<QToolBar*>("mainToolBar");
    QVERIFY(!mainToolBar->findChild<QToolButton*>("insertStickyNoteButton"));

    // The context menu of the toolbars lists the toolbars and the docks, not the advanced find
    std::unique_ptr<QMenu> popupMenu(window.createPopupMenu());
    QVERIFY(popupMenu);
    QStringList popupTexts;
    for (QAction* action : popupMenu->actions())
    {
        popupTexts << action->text();
    }
    QVERIFY(popupTexts.contains("Standard"));
    QAction* advancedFind = window.findChild<QAction*>("actionAdvancedFind");
    QVERIFY(advancedFind);
    QVERIFY(!popupMenu->actions().contains(advancedFind));

    // It stays in the Edit menu
    QMenu* editMenu = window.findChild<QMenu*>("menuEdit");
    QVERIFY(editMenu && editMenu->actions().contains(advancedFind));

    // Optimize Images is in the Tools menu only, not in the standard toolbar
    QAction* optimizeImages = window.findChild<QAction*>("actionOptimizeImages");
    QVERIFY(optimizeImages);
    QVERIFY(!mainToolBar->actions().contains(optimizeImages));
    QVERIFY(!optimizeImages->associatedObjects().isEmpty());
}

void EditorMainWindowTest::customizedToolBarsAreRestored()
{
    // The page number and the background button moved to the Navigation toolbar,
    // the Pages toolbar is empty, the Insert toolbar has no sticky notes button
    {
        QSettings toolBarSettings = settings();
        toolBarSettings.setValue("ToolBars/NavigationToolBar", "actionGoToNextPage;separator;widgetPageNumber;actionPageBackground");
        toolBarSettings.setValue("ToolBars/PagesToolBar", "");
        toolBarSettings.setValue("ToolBars/InsertToolBar", "actionInlineText;actionEraser");
    }

    {
        PDFEditorMainWindow window;
        PDFToolBarManager* manager = window.getToolBarManager();
        QVERIFY(manager);
        QCOMPARE(manager->getToolBars().size(), size_t(4));

        QToolBar* navigationToolBar = window.findChild<QToolBar*>("NavigationToolBar");
        QCOMPARE(PDFToolBarManager::getLayout(navigationToolBar), (QStringList{ "actionGoToNextPage", "separator", "widgetPageNumber", "actionPageBackground" }));
        QCOMPARE(navigationToolBar->widgetForAction(manager->findItem("widgetPageNumber")), window.findChild<QSpinBox*>("pageNumberSpinBox"));
        QToolButton* backgroundButton = qobject_cast<QToolButton*>(navigationToolBar->widgetForAction(window.findChild<QAction*>("actionPageBackground")));
        QVERIFY(backgroundButton);
        QCOMPARE(backgroundButton->popupMode(), QToolButton::InstantPopup);

        QVERIFY(window.findChild<QToolBar*>("PagesToolBar")->actions().isEmpty());
        QCOMPARE(PDFToolBarManager::getLayout(window.findChild<QToolBar*>("InsertToolBar")), (QStringList{ "actionInlineText", "actionEraser" }));

        // The widgets which are not in a toolbar still exist (owned by their items)
        QWidgetAction* pageCountItem = qobject_cast<QWidgetAction*>(manager->findItem("widgetPageCount"));
        QWidgetAction* stickyNotesItem = qobject_cast<QWidgetAction*>(manager->findItem("widgetStickyNotes"));
        QVERIFY(pageCountItem && stickyNotesItem);
        QCOMPARE(pageCountItem->defaultWidget()->objectName(), QString("pageNumberLabel"));
        QCOMPARE(stickyNotesItem->defaultWidget()->objectName(), QString("insertStickyNoteButton"));
        QVERIFY(!pageCountItem->defaultWidget()->isVisible());

        // Default content of the Standard toolbar, the Style toolbar is not managed
        QToolBar* mainToolBar = window.findChild<QToolBar*>("mainToolBar");
        QCOMPARE(PDFToolBarManager::getLayout(mainToolBar), manager->getDefaultLayout(mainToolBar));
        QVERIFY(manager->getDefaultLayout(window.findChild<QToolBar*>("InsertToolBar")).contains("widgetStickyNotes"));
    }

    QSettings toolBarSettings = settings();
    toolBarSettings.remove("ToolBars");
}

void EditorMainWindowTest::toolBarsPageOfOptions()
{
    PDFEditorMainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QStringList pageNames;
    QStringList categoryNames;
    bool hasBackground = false;
    QTimer::singleShot(500, [&]()
    {
        QDialog* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog)
        {
            return;
        }

        QListWidget* pages = dialog->findChild<QListWidget*>("optionsPagesWidget");
        for (int i = 0; pages && i < pages->count(); ++i)
        {
            pageNames << pages->item(i)->text();
        }

        PDFToolBarsSettingsWidget* widget = dialog->findChild<PDFToolBarsSettingsWidget*>();
        if (!widget)
        {
            dialog->reject();
            return;
        }

        QComboBox* categories = widget->findChild<QComboBox*>("toolBarsCategoryComboBox");
        for (int i = 0; i < categories->count(); ++i)
        {
            categoryNames << categories->itemText(i);
        }

        // The background submenu of the Pages menu can be put in a toolbar
        QListWidget* available = widget->findChild<QListWidget*>("toolBarsAvailableList");
        for (int i = 0; i < available->count(); ++i)
        {
            hasBackground = hasBackground || available->item(i)->data(Qt::UserRole).toString() == "actionPageBackground";
        }

        // Pages toolbar: the first item is removed, then OK
        QComboBox* toolBars = widget->findChild<QComboBox*>("toolBarsToolBarComboBox");
        toolBars->setCurrentIndex(toolBars->findText("Pages"));
        QListWidget* toolBarList = widget->findChild<QListWidget*>("toolBarsToolBarList");
        toolBarList->setCurrentRow(0);
        widget->findChild<QPushButton*>("toolBarsRemoveButton")->click();
        dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    window.findChild<QAction*>("actionOptions")->trigger();

    const qsizetype generalIndex = pageNames.indexOf("UI - General");
    QVERIFY(generalIndex >= 0);
    QCOMPARE(pageNames.value(generalIndex + 1), QString("UI - Toolbars"));
    QVERIFY(categoryNames.contains("Pages > Background"));
    QVERIFY(categoryNames.contains("Other Items"));
    QCOMPARE(categoryNames.value(0), QString("All"));
    QVERIFY(hasBackground);

    // Applied and stored
    QToolBar* pagesToolBar = window.findChild<QToolBar*>("PagesToolBar");
    QStringList expectedLayout = window.getToolBarManager()->getDefaultLayout(pagesToolBar);
    expectedLayout.removeFirst();
    QCOMPARE(PDFToolBarManager::getLayout(pagesToolBar), expectedLayout);
    QSettings toolBarSettings = settings();
    QCOMPARE(toolBarSettings.value("ToolBars/PagesToolBar").toString(), expectedLayout.join(';'));
    toolBarSettings.remove("ToolBars");

    window.close();
}

void EditorMainWindowTest::ocrActionsInEditMenu()
{
    // The OCR actions follow Prepare Scanned Pages at the end of the Edit menu
    PDFEditorMainWindow window;
    QMenu* editMenu = window.findChild<QMenu*>("menuEdit");
    QVERIFY(editMenu);

    QStringList names;
    for (QAction* action : editMenu->actions())
    {
        names << action->objectName();
    }
    const QStringList ocrActions{ "actionPrepareScannedPages", "actionRecognizeTextQuick", "actionRecognizeText", "actionPutOCRTextInLayer", "actionBatchRecognizeText", "actionManageOCRLanguages" };
    const qsizetype index = names.indexOf(ocrActions.front());
    QVERIFY(index >= 0);
    QCOMPARE(names.mid(index, ocrActions.size()), ocrActions);

    for (const QString& name : ocrActions)
    {
        QAction* action = window.findChild<QAction*>(name);
        QVERIFY2(action->isVisible(), qPrintable(name));
    }

    // Without a document, only the languages and the batch recognition can be used
    QVERIFY(!window.findChild<QAction*>("actionRecognizeText")->isEnabled());
    QVERIFY(!window.findChild<QAction*>("actionPutOCRTextInLayer")->isEnabled());
    QVERIFY(!window.findChild<QAction*>("actionRecognizeTextQuick")->isEnabled());

    // Recognize Text (simplified OCR): shortcut, icon, in the Standard toolbar; the dialog
    // is Recognize Text (Advanced)
    QAction* quick = window.findChild<QAction*>("actionRecognizeTextQuick");
    QCOMPARE(quick->shortcut(), QKeySequence("Ctrl+Alt+R"));
    QVERIFY(!quick->icon().isNull());
    QVERIFY(window.findChild<QToolBar*>("mainToolBar")->actions().contains(quick));
    QCOMPARE(window.findChild<QAction*>("actionRecognizeText")->text(), QString("Recognize Text (&Advanced)..."));
    QVERIFY(window.findChild<QAction*>("actionBatchRecognizeText")->isEnabled());
    QVERIFY(window.findChild<QAction*>("actionManageOCRLanguages")->isEnabled());
}

void EditorMainWindowTest::pageBackgrounds()
{
    // Document with one page
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fileName = directory.filePath("page.pdf");
    {
        pdf::PDFDocumentBuilder builder;
        builder.appendPage(QRectF(0, 0, 595, 842));
        const pdf::PDFDocument document = builder.build();
        pdf::PDFDocumentWriter writer(nullptr);
        QVERIFY(writer.write(fileName, &document, false));
    }

    PDFEditorMainWindow window;
    QMenu* backgroundMenu = window.findChild<QMenu*>("menuPageBackground");
    QMenu* allPagesMenu = window.findChild<QMenu*>("menuPageBackgroundAllPages");
    QVERIFY(backgroundMenu);
    QVERIFY(allPagesMenu);

    auto actionNames = [](QMenu* menu)
    {
        QStringList names;
        for (QAction* action : menu->actions())
        {
            if (!action->isSeparator() && !action->menu())
            {
                names << action->objectName();
            }
        }
        return names;
    };

    // Plain and Ruled of inkpage, then the backgrounds taken from Xournal++
    const QStringList backgrounds = { "Plain", "Ruled", "Lines", "LinesMargin", "LinesRightMargin", "Graph", "GraphBorder",
                                      "GraphBorderBold", "Dotted", "IsometricDotted", "IsometricGraph", "Staves" };
    QStringList expectedNames;
    QStringList expectedAllPagesNames;
    for (const QString& background : backgrounds)
    {
        expectedNames << "actionPageBackground" + background;
        expectedAllPagesNames << "actionPageBackground" + background + "AllPages";
    }
    QCOMPARE(actionNames(backgroundMenu), expectedNames);
    QCOMPARE(actionNames(allPagesMenu), expectedAllPagesNames);
    QVERIFY(backgroundMenu->actions().contains(allPagesMenu->menuAction()));

    // One list without a section; a single separator before the submenu of all pages
    auto separatorCount = [](QMenu* menu) { return std::count_if(menu->actions().cbegin(), menu->actions().cend(), [](QAction* action) { return action->isSeparator(); }); };
    QCOMPARE(separatorCount(allPagesMenu), 0);
    QCOMPARE(separatorCount(backgroundMenu), 1);
    QCOMPARE(backgroundMenu->actions().indexOf(allPagesMenu->menuAction()), backgroundMenu->actions().size() - 1);

    // Without a document, the backgrounds are disabled
    QAction* graph = window.findChild<QAction*>("actionPageBackgroundGraph");
    QAction* plain = window.findChild<QAction*>("actionPageBackgroundPlain");
    QAction* dottedAllPages = window.findChild<QAction*>("actionPageBackgroundDottedAllPages");
    QVERIFY(!graph->isEnabled());

    PDFProgramController* controller = window.getProgramController();
    controller->openDocument(fileName);
    QTRY_VERIFY(controller->getDocument());
    QVERIFY(graph->isEnabled());

    // The background of the page is set, and checked in the menu
    graph->trigger();
    QCOMPARE(pdf::PDFPageOrganizer::getBackground(controller->getDocument(), 0), pdf::PDFPageOrganizer::Background::Graph);
    Q_EMIT backgroundMenu->aboutToShow();
    QVERIFY(graph->isChecked());
    QVERIFY(!plain->isChecked());

    dottedAllPages->trigger();
    QCOMPARE(pdf::PDFPageOrganizer::getBackground(controller->getDocument(), 0), pdf::PDFPageOrganizer::Background::Dotted);
    Q_EMIT backgroundMenu->aboutToShow();
    QVERIFY(window.findChild<QAction*>("actionPageBackgroundDotted")->isChecked());
    QVERIFY(!graph->isChecked());

    plain->trigger();
    QCOMPARE(pdf::PDFPageOrganizer::getBackground(controller->getDocument(), 0), pdf::PDFPageOrganizer::Background::Plain);
}

void EditorMainWindowTest::layersPage()
{
    // A document with a square in the note layer
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fileName = directory.filePath("layers.pdf");
    pdf::PDFObjectReference square;
    {
        pdf::PDFDocumentBuilder builder;
        const pdf::PDFObjectReference page = builder.appendPage(QRectF(0, 0, 595, 842));
        square = builder.createAnnotationSquare(page, QRectF(50, 50, 100, 100), 1.0, Qt::black, Qt::black, "Title", QString(), QString());
        builder.setAnnotationNoteLayer(square);
        const pdf::PDFDocument document = builder.build();
        pdf::PDFDocumentWriter writer(nullptr);
        QVERIFY(writer.write(fileName, &document, false));
    }

    PDFEditorMainWindow window;
    PDFProgramController* controller = window.getProgramController();
    controller->openDocument(fileName);
    QTRY_VERIFY(controller->getDocument());

    PDFSidebarWidget* sidebar = window.findChild<PDFSidebarWidget*>();
    QVERIFY(sidebar);
    QVERIFY(!sidebar->isEmpty(PDFSidebarWidget::OptionalContent));
    QToolBar* layersToolBar = sidebar->findChild<QToolBar*>("layersToolBar");
    QVERIFY(layersToolBar);
    QStringList toolBarActions;
    for (QAction* action : layersToolBar->actions())
    {
        if (!action->isSeparator())
        {
            toolBarActions << action->objectName();
        }
    }
    QCOMPARE(toolBarActions, (QStringList{ "actionLayerNew", "actionLayerDelete", "actionLayerMoveUp", "actionLayerMoveDown" }));

    pdf::PDFDrawWidgetProxy* proxy = controller->getPdfWidget()->getDrawWidgetProxy();
    auto layers = [controller]() { return pdf::PDFDocumentBuilder(controller->getDocument()).getOptionalContentGroupsInOrder(); };
    auto properties = [controller]() { return controller->getDocument()->getCatalog()->getOptionalContentProperties(); };
    const pdf::PDFObjectReference notes = properties()->findOptionalContentGroup("Notes");
    QVERIFY(notes.isValid());
    QCOMPARE(proxy->getActiveLayer(), notes);

    // A new layer is at the top, it is the active layer
    const pdf::PDFObjectReference answers = sidebar->createLayer("Answers");
    QVERIFY(answers.isValid());
    QCOMPARE(layers(), (std::vector<pdf::PDFObjectReference>{ answers, notes }));
    QCOMPARE(proxy->getActiveLayer(), answers);

    // Moved down, renamed, not printed, hidden
    QVERIFY(sidebar->moveLayer(answers, 1));
    QCOMPARE(layers(), (std::vector<pdf::PDFObjectReference>{ notes, answers }));
    QVERIFY(!sidebar->moveLayer(answers, 1));
    QVERIFY(sidebar->renameLayer(answers, "Solutions"));
    QCOMPARE(properties()->getOptionalContentGroup(answers).getName(), QString("Solutions"));
    QVERIFY(sidebar->setLayerPrinted(answers, false));
    QVERIFY(!pdf::PDFDocumentBuilder(controller->getDocument()).isOptionalContentGroupPrinted(answers));
    sidebar->setLayerVisible(answers, false);
    QCOMPARE(proxy->getOptionalContentActivity()->getState(answers), pdf::OCState::OFF);
    QCOMPARE(proxy->getActiveLayer(), answers);

    // The note layer is deleted, its square moves to the other layer
    QVERIFY(!sidebar->deleteLayer(notes, false, notes));
    QVERIFY(sidebar->deleteLayer(notes, false, answers));
    QCOMPARE(layers(), (std::vector<pdf::PDFObjectReference>{ answers }));
    const pdf::PDFAnnotationPtr annotation = pdf::PDFAnnotation::parse(&controller->getDocument()->getStorage(), square);
    QCOMPARE(annotation->getOptionalContent(), answers);

    // Each operation is an undo step
    window.findChild<QAction*>("actionUndo")->trigger();
    QCOMPARE(layers(), (std::vector<pdf::PDFObjectReference>{ notes, answers }));

    // After the undo, the square is in the note layer again: deleting the other layer
    // (without objects) keeps it, deleting the note layer with its objects deletes it
    QCOMPARE(pdf::PDFAnnotation::parse(&controller->getDocument()->getStorage(), square)->getOptionalContent(), notes);
    QVERIFY(sidebar->deleteLayer(answers, true));
    QCOMPARE(layers(), (std::vector<pdf::PDFObjectReference>{ notes }));
    QCOMPARE(controller->getDocument()->getCatalog()->getPage(0)->getAnnotations(), (std::vector<pdf::PDFObjectReference>{ square }));
    QVERIFY(sidebar->deleteLayer(notes, true));
    QVERIFY(controller->getDocument()->getCatalog()->getPage(0)->getAnnotations().empty());
    QVERIFY(!properties()->isValid());

    // Without layers, the page stays available (a layer can be created)
    QVERIFY(!sidebar->isEmpty(PDFSidebarWidget::OptionalContent));
}

void EditorMainWindowTest::annotationWindowIsOneUndoStep()
{
    // A document with an inline text (no background, no border)
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fileName = directory.filePath("text.pdf");
    {
        pdf::PDFDocumentBuilder builder;
        const pdf::PDFObjectReference page = builder.appendPage(QRectF(0, 0, 595, 842));
        pdf::PDFFreeTextStyle style;
        style.fontSize = 12.0;
        builder.createAnnotationFreeText(page, QRectF(100, 600, 200, 40), "Title", QString(), "Hello", style, false);
        const pdf::PDFDocument document = builder.build();
        pdf::PDFDocumentWriter writer(nullptr);
        QVERIFY(writer.write(fileName, &document, false));
    }

    PDFEditorMainWindow window;
    window.resize(1000, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    PDFProgramController* controller = window.getProgramController();
    controller->openDocument(fileName);
    QTRY_VERIFY(controller->getDocument());

    const pdf::PDFObjectReference freeText = controller->getDocument()->getCatalog()->getPage(0)->getAnnotations().front();
    auto properties = [&]() { return pdf::PDFAnnotationManipulator::getProperties(&controller->getDocument()->getStorage(), freeText); };
    QCOMPARE(properties().text, QString("Hello"));

    pdf::PDFWidgetAnnotationManager* annotationManager = controller->getPdfWidget()->getDrawWidgetProxy()->getAnnotationManager();
    annotationManager->setSelectedAnnotations({ freeText });
    QWidget* pageWidget = controller->getPdfWidget()->getDrawWidget()->getWidget();
    pageWidget->setFocus();

    // F2 opens the simplified window; the text, the font, the background and the border are changed
    auto editWithWindow = [&](const std::function<void(pdf::PDFAnnotationPropertiesDialog*)>& onDialog)
    {
        bool isShown = false;
        QTimer timer;
        QObject::connect(&timer, &QTimer::timeout, [&]()
        {
            pdf::PDFAnnotationPropertiesDialog* dialog = qobject_cast<pdf::PDFAnnotationPropertiesDialog*>(QApplication::activeModalWidget());
            if (dialog && !isShown)
            {
                isShown = true;
                onDialog(dialog);
            }
        });
        timer.start(20);
        QTest::keyClick(pageWidget, Qt::Key_F2);
        timer.stop();
        return isShown;
    };

    QVERIFY(editWithWindow([](pdf::PDFAnnotationPropertiesDialog* dialog)
    {
        dialog->findChild<QPlainTextEdit*>("textEdit")->setPlainText("Hello world");
        dialog->setTextFont("Helvetica", 16.0);
        dialog->findChild<QCheckBox*>("noFillCheckBox")->setChecked(false);
        dialog->findChild<pdf::PDFColorButton*>("fillColorButton")->setColor(Qt::yellow);
        dialog->findChild<QCheckBox*>("noStrokeCheckBox")->setChecked(false);
        dialog->findChild<pdf::PDFColorButton*>("strokeColorButton")->setColor(Qt::green);
        dialog->accept();
    }));

    pdf::PDFAnnotationProperties edited = properties();
    QCOMPARE(edited.text, QString("Hello world"));
    QCOMPARE(edited.fontSize, 16.0);
    QCOMPARE(edited.fillColor.rgb(), QColor(Qt::yellow).rgb());
    QCOMPARE(edited.strokeColor.rgb(), QColor(Qt::green).rgb());
    QCOMPARE(edited.borderWidth, 1.0);

    // Cancel changes nothing
    QVERIFY(editWithWindow([](pdf::PDFAnnotationPropertiesDialog* dialog)
    {
        dialog->findChild<QPlainTextEdit*>("textEdit")->setPlainText("Cancelled");
        dialog->reject();
    }));
    QCOMPARE(properties().text, QString("Hello world"));

    // One undo step restores all the properties, redo applies them again
    window.findChild<QAction*>("actionUndo")->trigger();
    const pdf::PDFAnnotationProperties restored = properties();
    QCOMPARE(restored.text, QString("Hello"));
    QCOMPARE(restored.fontSize, 12.0);
    QVERIFY(!restored.fillColor.isValid());
    QVERIFY(!restored.strokeColor.isValid());

    window.findChild<QAction*>("actionRedo")->trigger();
    QCOMPARE(properties().text, QString("Hello world"));
    QCOMPARE(properties().strokeColor.rgb(), QColor(Qt::green).rgb());
}

void EditorMainWindowTest::thumbnailMenuAddsOutlineItem()
{
    // A document with three pages, without outline
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fileName = directory.filePath("pages.pdf");
    {
        pdf::PDFDocumentBuilder builder;
        for (int i = 0; i < 3; ++i)
        {
            builder.appendPage(QRectF(0, 0, 595, 842));
        }
        const pdf::PDFDocument document = builder.build();
        pdf::PDFDocumentWriter writer(nullptr);
        QVERIFY(writer.write(fileName, &document, false));
    }

    PDFEditorMainWindow window;
    window.resize(1000, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    PDFProgramController* controller = window.getProgramController();
    controller->openDocument(fileName);
    QTRY_VERIFY(controller->getDocument());

    QAction* outlineAction = window.findChild<QAction*>("actionPageAddToOutline");
    QVERIFY(outlineAction);
    QMenu* pagesMenu = window.findChild<QMenu*>("menuPages");
    QVERIFY(pagesMenu && pagesMenu->actions().contains(outlineAction));

    // The entry of the menu of a thumbnail: the item points to the page of the thumbnail,
    // its title is edited at once in the outline
    auto addOutlineItem = [&](pdf::PDFInteger pageIndex, const QString& title)
    {
        controller->setPageOperationTarget(pageIndex);
        outlineAction->trigger();
        controller->setPageOperationTarget(std::nullopt);

        QTreeView* outlineTreeView = window.findChild<QTreeView*>("outlineTreeView");
        QLineEdit* editor = outlineTreeView ? outlineTreeView->findChild<QLineEdit*>() : nullptr;
        if (editor && editor->isVisible())
        {
            editor->setText(title);
            QTest::keyClick(editor, Qt::Key_Return);
        }
    };

    auto outline = [&]()
    {
        std::vector<std::pair<QString, pdf::PDFInteger>> items;
        const QSharedPointer<pdf::PDFOutlineItem> root = controller->getDocument()->getCatalog()->getOutlineRootPtr();
        for (size_t i = 0; root && i < root->getChildCount(); ++i)
        {
            const pdf::PDFOutlineItem* item = root->getChild(i);
            const pdf::PDFActionGoTo* goTo = dynamic_cast<const pdf::PDFActionGoTo*>(item->getAction());
            const pdf::PDFInteger pageIndex = goTo ? pdf::PDFInteger(controller->getDocument()->getCatalog()->getPageIndexFromPageReference(goTo->getDestination().getPageReference())) : -1;
            items.emplace_back(item->getTitle(), pageIndex);
        }
        return items;
    };

    addOutlineItem(2, "Chapter 3");
    QTRY_COMPARE(outline().size(), size_t(1));
    QCOMPARE(outline().front(), std::make_pair(QString("Chapter 3"), pdf::PDFInteger(2)));

    // The items are in the order of the pages
    addOutlineItem(0, "Chapter 1");
    QTRY_COMPARE(outline().size(), size_t(2));
    QCOMPARE(outline()[0], std::make_pair(QString("Chapter 1"), pdf::PDFInteger(0)));
    QCOMPARE(outline()[1], std::make_pair(QString("Chapter 3"), pdf::PDFInteger(2)));

    // Each item is one undo step
    window.findChild<QAction*>("actionUndo")->trigger();
    QCOMPARE(outline().size(), size_t(1));
}

void EditorMainWindowTest::wheelChangesPageSmoothly()
{
    // A document without /PageLayout opens in the Continuous layout (not Single page, which
    // changes the page at once): the wheel scrolls smoothly from a page to the next one
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fileName = directory.filePath("pages.pdf");
    {
        pdf::PDFDocumentBuilder builder;
        for (int i = 0; i < 3; ++i)
        {
            builder.appendPage(QRectF(0, 0, 595, 842));
        }
        const pdf::PDFDocument document = builder.build();
        pdf::PDFDocumentWriter writer(nullptr);
        QVERIFY(writer.write(fileName, &document, false));
    }

    PDFEditorMainWindow window;
    window.resize(1000, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    PDFProgramController* controller = window.getProgramController();
    controller->openDocument(fileName);
    QTRY_VERIFY(controller->getDocument());

    pdf::PDFWidget* pdfWidget = controller->getPdfWidget();
    pdf::PDFDrawWidgetProxy* proxy = pdfWidget->getDrawWidgetProxy();
    QAction* continuous = window.findChild<QAction*>("actionPageLayoutContinuous");
    QAction* singlePage = window.findChild<QAction*>("actionPageLayoutSinglePage");
    QVERIFY(continuous && singlePage);
    QCOMPARE(proxy->getPageLayout(), pdf::PageLayout::OneColumn);
    QVERIFY(continuous->isChecked());

    // The wheel moves the pages by small steps, the next page comes progressively
    QWidget* drawWidget = pdfWidget->getDrawWidget()->getWidget();
    QScrollBar* verticalScrollbar = pdfWidget->getVerticalScrollbar();
    const int pageHeight = verticalScrollbar->pageStep();
    QVERIFY(pageHeight > 100);
    int lastValue = verticalScrollbar->value();
    int largestStep = 0;
    for (int i = 0; i < 100 && pdfWidget->getDrawWidget()->getCurrentPages().front() == 0; ++i)
    {
        const QPointF position = drawWidget->rect().center();
        QWheelEvent wheelEvent(position, drawWidget->mapToGlobal(position), QPoint(), QPoint(0, -QWheelEvent::DefaultDeltasPerStep),
                               Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(drawWidget, &wheelEvent);
        for (int j = 0; j < 5; ++j)
        {
            QTest::qWait(10);
            largestStep = qMax(largestStep, verticalScrollbar->value() - lastValue);
            lastValue = verticalScrollbar->value();
        }
    }
    QVERIFY(pdfWidget->getDrawWidget()->getCurrentPages().front() > 0);
    QVERIFY(largestStep > 0);
    QVERIFY2(largestStep <= pageHeight / 5, qPrintable(QString("%1 %2").arg(largestStep).arg(pageHeight)));

    // The layout chosen by the user is remembered for the document, the layout of the
    // document is not stored
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(), QCoreApplication::applicationName());
    settings.setValue(QString("PageLayoutPerDocumentSettings/%1").arg(QFileInfo(fileName).absoluteFilePath()), "SinglePage");
    settings.sync();
    singlePage->trigger();
    controller->closeDocument();
    settings.sync();
    QVERIFY(!settings.childGroups().contains("PageLayoutPerDocumentSettings"));
    QCOMPARE(settings.value(QString("PageLayoutChosenPerDocument/%1").arg(QFileInfo(fileName).absoluteFilePath())).toString(), QString("SinglePage"));
    controller->openDocument(fileName);
    QTRY_VERIFY(controller->getDocument());
    QCOMPARE(proxy->getPageLayout(), pdf::PageLayout::SinglePage);
    continuous->trigger();
    controller->closeDocument();
    settings.sync();
    settings.beginGroup("PageLayoutChosenPerDocument");
    QVERIFY(settings.childKeys().isEmpty());
    settings.endGroup();
    controller->openDocument(fileName);
    QTRY_VERIFY(controller->getDocument());
    QCOMPARE(proxy->getPageLayout(), pdf::PageLayout::OneColumn);
}

void EditorMainWindowTest::dragWithoutToolDoesNotMovePages()
{
    // Without a tool, a drag on an empty area of a page selects (rubber band), it does not
    // move the pages like the hand tool, and the cursor is not a hand
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fileName = directory.filePath("pages.pdf");
    pdf::PDFObjectReference square;
    {
        pdf::PDFDocumentBuilder builder;
        for (int i = 0; i < 3; ++i)
        {
            const pdf::PDFObjectReference page = builder.appendPage(QRectF(0, 0, 595, 842));
            const pdf::PDFObjectReference annotation = builder.createAnnotationSquare(page, QRectF(250, 380, 95, 80), 1.0, Qt::yellow, Qt::red, "Square", QString(), QString());
            if (i == 0)
            {
                square = annotation;
            }
        }
        const pdf::PDFDocument document = builder.build();
        pdf::PDFDocumentWriter writer(nullptr);
        QVERIFY(writer.write(fileName, &document, false));
    }

    PDFEditorMainWindow window;
    window.resize(1000, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    PDFProgramController* controller = window.getProgramController();
    controller->openDocument(fileName);
    QTRY_VERIFY(controller->getDocument());

    pdf::PDFWidget* pdfWidget = controller->getPdfWidget();
    pdf::PDFDrawWidgetProxy* proxy = pdfWidget->getDrawWidgetProxy();
    pdf::PDFWidgetAnnotationManager* annotationManager = proxy->getAnnotationManager();
    QWidget* drawWidget = pdfWidget->getDrawWidget()->getWidget();
    QScrollBar* verticalScrollbar = pdfWidget->getVerticalScrollbar();
    QVERIFY(!window.findChild<QAction*>("actionHandTool")->isChecked());

    // The square of the first page, on the screen
    const pdf::PDFWidgetSnapshot snapshot = proxy->getSnapshot();
    const pdf::PDFWidgetSnapshot::SnapshotItem* pageSnapshot = snapshot.getPageSnapshot(0);
    QVERIFY(pageSnapshot);
    const QRect squareRect = pageSnapshot->pageToDeviceMatrix.mapRect(QRectF(250, 380, 95, 80)).normalized().toRect();
    QVERIFY(drawWidget->rect().contains(squareRect));

    // A drag around the square, from an empty area of the page: the pages stay, the square is selected
    const QPoint start = squareRect.topLeft() - QPoint(20, 20);
    const QPoint end = squareRect.bottomRight() + QPoint(20, 20);
    const int value = verticalScrollbar->value();
    QTest::mousePress(drawWidget, Qt::LeftButton, Qt::NoModifier, start);
    for (int i = 1; i <= 4; ++i)
    {
        const QPoint point = start + (end - start) * i / 4;
        QMouseEvent moveEvent(QEvent::MouseMove, point, drawWidget->mapToGlobal(point), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(drawWidget, &moveEvent);
    }
    QTest::mouseRelease(drawWidget, Qt::LeftButton, Qt::NoModifier, end);
    QCOMPARE(verticalScrollbar->value(), value);
    QVERIFY(annotationManager->getSelectedAnnotations() == std::vector<pdf::PDFObjectReference>{ square });

    // A click on an empty area clears the selection, the pages stay
    QTest::mouseClick(drawWidget, Qt::LeftButton, Qt::NoModifier, start);
    QVERIFY(!annotationManager->hasSelection());
    QCOMPARE(verticalScrollbar->value(), value);

    // The cursor is not a hand
    QVERIFY(drawWidget->cursor().shape() != Qt::OpenHandCursor);
    QVERIFY(drawWidget->cursor().shape() != Qt::ClosedHandCursor);
}

void EditorMainWindowTest::handToolMovesPages()
{
    // The hand tool (H) moves the pages by a drag, even over an annotation: nothing is
    // selected or changed. Esc or another tool turns it off.

    // H stored for Fit Height before the hand tool existed is not loaded (H is the key of the hand tool)
    {
        QSettings settings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(), QCoreApplication::applicationName());
        settings.setValue("Actions/actionFitHeight", "H");
        settings.remove("Actions/actionHandTool");
        settings.sync();
    }

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fileName = directory.filePath("pages.pdf");
    {
        pdf::PDFDocumentBuilder builder;
        for (int i = 0; i < 3; ++i)
        {
            const pdf::PDFObjectReference page = builder.appendPage(QRectF(0, 0, 595, 842));
            builder.createAnnotationSquare(page, QRectF(20, 20, 555, 802), 1.0, Qt::yellow, Qt::red, "Square", QString(), QString());
        }
        const pdf::PDFDocument document = builder.build();
        pdf::PDFDocumentWriter writer(nullptr);
        QVERIFY(writer.write(fileName, &document, false));
    }

    PDFEditorMainWindow window;
    window.resize(1000, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    PDFProgramController* controller = window.getProgramController();
    controller->openDocument(fileName);
    QTRY_VERIFY(controller->getDocument());

    pdf::PDFWidget* pdfWidget = controller->getPdfWidget();
    pdf::PDFWidgetAnnotationManager* annotationManager = pdfWidget->getDrawWidgetProxy()->getAnnotationManager();
    QWidget* drawWidget = pdfWidget->getDrawWidget()->getWidget();
    QScrollBar* verticalScrollbar = pdfWidget->getVerticalScrollbar();
    QAction* handTool = window.findChild<QAction*>("actionHandTool");
    QAction* fitHeight = window.findChild<QAction*>("actionFitHeight");
    QAction* rectangle = window.findChild<QAction*>("actionCreateRectangle");
    QVERIFY(handTool && fitHeight && rectangle);
    QCOMPARE(handTool->shortcut(), QKeySequence("H"));
    QCOMPARE(fitHeight->shortcut(), QKeySequence("Shift+H"));

    // The button is in the Navigation toolbar
    bool hasButton = false;
    for (QToolBar* toolBar : window.findChildren<QToolBar*>())
    {
        hasButton = hasButton || toolBar->widgetForAction(handTool);
    }
    QVERIFY(hasButton);

    // Without the tool, a click selects the annotation under the mouse (not at the center:
    // a test moving the mouse to the center would not get its move event)
    const QPoint start = drawWidget->rect().center() + QPoint(40, 60);
    QTest::mouseClick(drawWidget, Qt::LeftButton, Qt::NoModifier, start);
    QTRY_VERIFY(annotationManager->hasSelection());
    annotationManager->clearSelection();
    QVERIFY(!annotationManager->hasSelection());

    // H turns the tool on, a drag over the annotation moves the pages
    drawWidget->setFocus();
    QTest::keyClick(drawWidget, Qt::Key_H);
    QVERIFY(handTool->isChecked());
    const pdf::PDFDocument* document = controller->getDocument();
    const int value = verticalScrollbar->value();
    const QPoint end = start - QPoint(0, 120);
    QTest::mousePress(drawWidget, Qt::LeftButton, Qt::NoModifier, start);
    QCOMPARE(drawWidget->cursor().shape(), Qt::ClosedHandCursor);
    for (int i = 1; i <= 4; ++i)
    {
        QMouseEvent moveEvent(QEvent::MouseMove, start + (end - start) * i / 4, drawWidget->mapToGlobal(start + (end - start) * i / 4), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(drawWidget, &moveEvent);
    }
    QTest::mouseRelease(drawWidget, Qt::LeftButton, Qt::NoModifier, end);
    QCOMPARE(verticalScrollbar->value(), value + 120);
    QCOMPARE(drawWidget->cursor().shape(), Qt::OpenHandCursor);
    QVERIFY(!annotationManager->hasSelection());
    QCOMPARE(controller->getDocument(), document);

    // A click or a double click selects or edits nothing
    // (the double click event is sent directly: QTest::mouseDClick leaves a state, which
    // breaks the first click of the next test)
    QTest::mouseClick(drawWidget, Qt::LeftButton, Qt::NoModifier, start);
    QMouseEvent doubleClickEvent(QEvent::MouseButtonDblClick, start, drawWidget->mapToGlobal(start), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(drawWidget, &doubleClickEvent);
    QTest::qWait(50);
    QVERIFY(!annotationManager->hasSelection());
    QVERIFY(!QApplication::activeModalWidget());
    QCOMPARE(controller->getDocument(), document);

    // Esc turns the tool off, another tool too
    QTest::keyClick(drawWidget, Qt::Key_Escape);
    QVERIFY(!handTool->isChecked());
    handTool->trigger();
    QVERIFY(handTool->isChecked());
    rectangle->trigger();
    QVERIFY(rectangle->isChecked());
    QVERIFY(!handTool->isChecked());
    rectangle->trigger();
    QTest::mouseMove(drawWidget, QPoint(5, 5));
}

void EditorMainWindowTest::reopensOnLastPageRead()
{
    // The page read when a document is closed is shown when it is opened again (like Evince)
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fileName = directory.filePath("pages.pdf");
    {
        pdf::PDFDocumentBuilder builder;
        for (int i = 0; i < 5; ++i)
        {
            builder.appendPage(QRectF(0, 0, 595, 842));
        }
        const pdf::PDFDocument document = builder.build();
        pdf::PDFDocumentWriter writer(nullptr);
        QVERIFY(writer.write(fileName, &document, false));
    }

    PDFEditorMainWindow window;
    window.resize(1000, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    PDFProgramController* controller = window.getProgramController();
    controller->openDocument(fileName);
    QTRY_VERIFY(controller->getDocument());

    pdf::PDFWidget* pdfWidget = controller->getPdfWidget();
    QCOMPARE(pdfWidget->getDrawWidget()->getCurrentPages().front(), pdf::PDFInteger(0));
    pdfWidget->getDrawWidgetProxy()->goToPage(3);
    QTRY_COMPARE(pdfWidget->getDrawWidget()->getCurrentPages().front(), pdf::PDFInteger(3));
    controller->closeDocument();
    QVERIFY(!controller->getDocument());

    controller->openDocument(fileName);
    QTRY_VERIFY(controller->getDocument());
    QTRY_COMPARE(pdfWidget->getDrawWidget()->getCurrentPages().front(), pdf::PDFInteger(3));
}

void EditorMainWindowTest::findText()
{
    // Edit > Find (Ctrl+F) shows the find box, the text typed in it is found
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fileName = directory.filePath("text.pdf");
    {
        QPdfWriter writer(fileName);
        writer.setPageSize(QPageSize(QPageSize::A4));
        writer.setResolution(72);
        QPainter painter(&writer);
        painter.drawText(QPointF(50, 50), "Hello inkpage");
        painter.drawText(QPointF(50, 100), "Second inkpage line");
        painter.end();
    }

    PDFEditorMainWindow window;
    window.setGeometry(400, 300, 900, 600);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    PDFProgramController* controller = window.getProgramController();
    controller->openDocument(fileName);
    QTRY_VERIFY(controller->getDocument());

    QAction* find = window.findChild<QAction*>("actionFind");
    QVERIFY(find);
    QTRY_VERIFY(find->isEnabled());
    window.menuBar()->hide(); // The search field is not visible, so the box is used
    find->trigger();

    auto findBox = [&window]() -> QDialog*
    {
        for (QDialog* candidate : window.findChildren<QDialog*>())
        {
            if (candidate->isVisible() && candidate->windowTitle().startsWith("Find"))
            {
                return candidate;
            }
        }
        return nullptr;
    };
    QTRY_VERIFY(findBox() != nullptr);
    QDialog* dialog = findBox();

    // The box is in the window (top right of the page view), on the screen of the window (it was
    // placed by coordinates relative to the window, outside the window, even outside the
    // screen, when the window was not at the origin of the screens)
    const QRect windowRect = window.frameGeometry();
    QVERIFY2(windowRect.contains(dialog->frameGeometry().topLeft()), qPrintable(QString("window %1,%2 %3x%4, box %5,%6").arg(windowRect.x()).arg(windowRect.y()).arg(windowRect.width()).arg(windowRect.height()).arg(dialog->x()).arg(dialog->y())));
    QVERIFY(window.screen()->availableGeometry().contains(dialog->frameGeometry()));

    QLineEdit* edit = dialog->findChild<QLineEdit*>();
    QVERIFY(edit);
    edit->setText("inkpage");
    Q_EMIT edit->editingFinished();
    QTRY_COMPARE(dialog->windowTitle(), QString("Find (1/2)"));

    window.findChild<QAction*>("actionFindNext")->trigger();
    QTRY_COMPARE(dialog->windowTitle(), QString("Find (2/2)"));

    window.close();
}

void EditorMainWindowTest::inlineTextColor()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fileName = directory.filePath("pages.pdf");
    {
        pdf::PDFDocumentBuilder builder;
        builder.appendPage(QRectF(0, 0, 595, 842));
        const pdf::PDFDocument document = builder.build();
        pdf::PDFDocumentWriter writer(nullptr);
        QVERIFY(writer.write(fileName, &document, false));
    }

    PDFEditorMainWindow window;
    window.resize(1000, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    PDFProgramController* controller = window.getProgramController();
    controller->openDocument(fileName);
    QTRY_VERIFY(controller->getDocument());

    pdf::PDFWidgetAnnotationManager* annotationManager = controller->getPdfWidget()->getDrawWidgetProxy()->getAnnotationManager();
    QAction* inlineText = window.findChild<QAction*>("actionInlineText");
    QAction* redAction = window.findChild<QAction*>("actionStyleColor6");
    QAction* blueAction = window.findChild<QAction*>("actionStyleColor4");
    QAction* otherColorAction = window.findChild<QAction*>("actionStyleOtherColor");
    QVERIFY(inlineText && redAction && blueAction && otherColorAction);

    inlineText->trigger();
    redAction->trigger();
    QVERIFY(redAction->isChecked());

    // Another color (not a predefined one) for the new text
    const QColor textColor(10, 120, 30);
    PDFAnnotationStyleToolBar* styleToolBar = window.findChild<PDFAnnotationStyleToolBar*>();
    QVERIFY(styleToolBar);
    styleToolBar->applyColor(textColor);

    // Two clicks give the text box, the text is typed in it at once (no dialog), Esc validates it
    QWidget* pageWidget = controller->getPdfWidget()->getDrawWidget()->getWidget();
    const QPoint start = pageWidget->rect().center() - QPoint(60, 20);
    const QPoint end = pageWidget->rect().center() + QPoint(60, 20);
    QTest::mouseMove(pageWidget, start);
    QTest::mousePress(pageWidget, Qt::LeftButton, Qt::NoModifier, start);
    QTest::mouseMove(pageWidget, end);
    QTest::mouseRelease(pageWidget, Qt::LeftButton, Qt::NoModifier, end);
    QTest::mousePress(pageWidget, Qt::LeftButton, Qt::NoModifier, end);
    QTest::mouseRelease(pageWidget, Qt::LeftButton, Qt::NoModifier, end);
    QVERIFY(!QApplication::activeModalWidget());
    QTRY_VERIFY(annotationManager->isInlineTextEditing());
    QTextEdit* editor = annotationManager->getInlineTextEditor();
    QTRY_VERIFY(editor->hasFocus());
    QVERIFY(!annotationManager->hasSelection());

    // inkpage: the colors stay enabled while the new text is typed (the tool is no longer
    // active and the text is not yet an annotation), they change the color of the text
    QVERIFY(!inlineText->isChecked());
    QVERIFY(redAction->isEnabled());
    QVERIFY(otherColorAction->isEnabled());
    QVERIFY(otherColorAction->isChecked());
    redAction->trigger();
    QCOMPARE(editor->palette().color(QPalette::Text).rgb(), redAction->data().value<QColor>().rgb());
    QVERIFY(redAction->isChecked());
    styleToolBar->applyColor(textColor);
    QCOMPARE(editor->palette().color(QPalette::Text).rgb(), textColor.rgb());

    // The empty text box is visible: a frame (blue) is painted around the editor, not under it
    auto isFramePixel = [&]()
    {
        const QImage image = pageWidget->grab().toImage();
        const QRect geometry = editor->geometry();
        const QColor left = image.pixelColor(geometry.left() - 1, geometry.center().y());
        const QColor top = image.pixelColor(geometry.center().x(), geometry.top() - 1);
        return left.blue() > 150 && left.red() < 100 && top.blue() > 150 && top.red() < 100;
    };
    QTRY_VERIFY(isFramePixel());
    QTest::keyClicks(editor, "Hello");
    QTRY_VERIFY(isFramePixel());
    const QPoint textCenter = editor->geometry().topLeft() + QPoint(10, 8);
    QTest::keyClick(editor, Qt::Key_Escape);
    QVERIFY(!annotationManager->isInlineTextEditing());

    // An existing text edited in place has the same frame (its handles are not drawn under the editor)
    QTest::mouseDClick(pageWidget, Qt::LeftButton, Qt::NoModifier, textCenter);
    QTRY_VERIFY(annotationManager->isInlineTextEditing());
    editor = annotationManager->getInlineTextEditor();
    QCOMPARE(editor->toPlainText(), QString("Hello"));
    QTRY_VERIFY(isFramePixel());
    QTest::keyClick(editor, Qt::Key_Escape);
    QVERIFY(!annotationManager->isInlineTextEditing());

    // The new inline text is selected, the color selector shows its color
    QTRY_VERIFY(annotationManager->hasSelection());
    QCOMPARE(annotationManager->getSelectedAnnotationsColor().rgb(), textColor.rgb());
    QVERIFY(!inlineText->isChecked());
    QVERIFY(otherColorAction->isEnabled());
    QVERIFY(otherColorAction->isChecked());
    QVERIFY(!redAction->isChecked());
    QCOMPARE(otherColorAction->icon().pixmap(32).toImage().pixelColor(16, 28).rgb(), textColor.rgb());

    // A predefined color changes the color of the text
    blueAction->trigger();
    QTRY_COMPARE(annotationManager->getSelectedAnnotationsColor().rgb(), blueAction->data().value<QColor>().rgb());
    QVERIFY(blueAction->isChecked());
    QVERIFY(!otherColorAction->isChecked());

    // The changes are not saved
    QTimer::singleShot(200, qApp, []()
    {
        if (QMessageBox* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))
        {
            box->button(box->button(QMessageBox::Discard) ? QMessageBox::Discard : QMessageBox::No)->click();
        }
    });
    window.close();
}

void EditorMainWindowTest::automaticDocumentRefresh()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fileName = directory.filePath("pages.pdf");
    const QString otherFileName = directory.filePath("other.pdf");
    auto writePages = [](const QString& name, int count)
    {
        pdf::PDFDocumentBuilder builder;
        for (int i = 0; i < count; ++i)
        {
            builder.appendPage(QRectF(0, 0, 595, 842));
        }
        const pdf::PDFDocument document = builder.build();
        pdf::PDFDocumentWriter writer(nullptr);
        return bool(writer.write(name, &document, false));
    };
    auto writeData = [](const QString& name, const QByteArray& data)
    {
        QFile file(name);
        return file.open(QFile::WriteOnly) && file.write(data) == data.size();
    };
    QVERIFY(writePages(fileName, 1));

    // The file is opened by a relative path
    const QString currentDirectory = QDir::currentPath();
    QVERIFY(QDir::setCurrent(directory.path()));
    const auto restoreDirectory = qScopeGuard([&currentDirectory]() { QDir::setCurrent(currentDirectory); });

    PDFEditorMainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    PDFProgramController* controller = window.getProgramController();
    QAction* refresh = window.findChild<QAction*>("actionAutomaticDocumentRefresh");
    QVERIFY(refresh);
    QVERIFY(!refresh->isChecked());
    controller->openDocument("pages.pdf");
    QTRY_VERIFY(controller->getDocument());
    auto pageCount = [controller]() { return int(controller->getDocument()->getCatalog()->getPageCount()); };
    QTRY_COMPARE(pageCount(), 1);

    // Not reloaded, when the option is off
    QVERIFY(writePages(otherFileName, 2));
    QVERIFY(QFile::remove(fileName));
    QVERIFY(QFile::rename(otherFileName, fileName));
    QTest::qWait(1200);
    QCOMPARE(pageCount(), 1);

    // The option is remembered by a new window
    refresh->trigger();
    QVERIFY(refresh->isChecked());
    {
        PDFEditorMainWindow otherWindow;
        QVERIFY(otherWindow.findChild<QAction*>("actionAutomaticDocumentRefresh")->isChecked());
    }

    // Replaced by a new file, several times
    for (int count = 3; count < 6; ++count)
    {
        QVERIFY(writePages(otherFileName, count));
        QVERIFY(QFile::remove(fileName));
        QTest::qWait(count == 4 ? 1000 : 0); // The file can be missing for a while
        QVERIFY(QFile::rename(otherFileName, fileName));
        QTRY_COMPARE(pageCount(), count);
    }

    // Written in two steps: the unfinished file is not shown
    QVERIFY(writePages(otherFileName, 7));
    QFile otherFile(otherFileName);
    QVERIFY(otherFile.open(QFile::ReadOnly));
    const QByteArray data = otherFile.readAll();
    otherFile.close();
    QVERIFY(writeData(fileName, "%PDF-1.7\n"));
    QTest::qWait(1500);
    QCOMPARE(pageCount(), 5);
    QVERIFY(writeData(fileName, data));
    QTRY_COMPARE(pageCount(), 7);

    // A document with unsaved changes is not reloaded
    QAction* addPage = window.findChild<QAction*>("actionPageAddBlank");
    QVERIFY(addPage);
    addPage->trigger();
    QTRY_COMPARE(pageCount(), 8);
    QVERIFY(writePages(fileName, 2));
    QTRY_VERIFY(window.statusBar()->currentMessage().contains("unsaved changes"));
    QCOMPARE(pageCount(), 8);

    // The file of the other program is overwritten only after a question
    int questions = 0;
    auto answer = [&questions](QMessageBox::StandardButton button)
    {
        QTimer::singleShot(200, qApp, [&questions, button]()
        {
            if (QMessageBox* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))
            {
                ++questions;
                box->button(button)->click();
            }
        });
    };
    QAction* save = window.findChild<QAction*>("actionSave");
    QVERIFY(save);
    QTRY_VERIFY(save->isEnabled());
    answer(QMessageBox::No);
    save->trigger();
    QCOMPARE(questions, 1);
    QFile unchanged(fileName);
    QVERIFY(unchanged.open(QFile::ReadOnly));
    const QByteArray unchangedData = unchanged.readAll();
    unchanged.close();
    answer(QMessageBox::Yes);
    save->trigger();
    QCOMPARE(questions, 2);
    QVERIFY(unchanged.open(QFile::ReadOnly));
    QVERIFY(unchanged.readAll() != unchangedData);
    unchanged.close();

    // The own save is not reloaded and the next change is
    QTest::qWait(1500);
    QCOMPARE(pageCount(), 8);
    QVERIFY(writePages(fileName, 3));
    QTRY_COMPARE(pageCount(), 3);

    refresh->trigger();
    window.close();
}

void EditorMainWindowTest::searchField()
{
    // The search field of the menu bar finds the text, Ctrl+F gives it the focus
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fileName = directory.filePath("text.pdf");
    {
        QPdfWriter writer(fileName);
        writer.setPageSize(QPageSize(QPageSize::A4));
        writer.setResolution(72);
        QPainter painter(&writer);
        painter.drawText(QPointF(50, 50), "Hello inkpage");
        painter.drawText(QPointF(50, 100), "Second Inkpage line");
        painter.drawText(QPointF(50, 150), "Third inkpages line");
        painter.end();
    }

    PDFEditorMainWindow window;
    window.setGeometry(400, 300, 900, 600);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QLineEdit* edit = window.findChild<QLineEdit*>("searchFieldEdit");
    QLabel* label = window.findChild<QLabel*>("searchFieldResult");
    QVERIFY(edit && label);
    QVERIFY(edit->isVisible());

    // The arrow buttons are at the right of the field: previous, then next result
    QToolButton* previousButton = window.findChild<QToolButton*>("searchFieldPreviousButton");
    QToolButton* nextButton = window.findChild<QToolButton*>("searchFieldNextButton");
    QVERIFY(previousButton && nextButton);
    QCOMPARE(previousButton->arrowType(), Qt::UpArrow);
    QCOMPARE(nextButton->arrowType(), Qt::DownArrow);
    QVERIFY(previousButton->isVisible() && nextButton->isVisible());
    QVERIFY(edit->geometry().right() < previousButton->x());
    QVERIFY(previousButton->geometry().right() < nextButton->x());
    QVERIFY(window.menuBar()->rect().contains(QRect(nextButton->mapTo(window.menuBar(), QPoint(0, 0)), nextButton->size())));
    for (const auto& [button, actionName] : { std::make_pair(previousButton, "actionFindPrevious"), std::make_pair(nextButton, "actionFindNext") })
    {
        const QKeySequence shortcut = window.findChild<QAction*>(actionName)->shortcut();
        QVERIFY(!shortcut.isEmpty());
        QVERIFY2(button->toolTip().contains(shortcut.toString(QKeySequence::NativeText)), qPrintable(button->toolTip()));
    }

    // Without a document, nothing is searched
    QTest::keyClicks(edit, "a");
    QTest::keyClick(edit, Qt::Key_Return);
    QVERIFY(!label->isVisible());
    QVERIFY(!previousButton->isEnabled() && !nextButton->isEnabled());
    edit->clear();

    PDFProgramController* controller = window.getProgramController();
    controller->openDocument(fileName);
    QTRY_VERIFY(controller->getDocument());
    pdf::PDFFindTextTool* tool = controller->getToolManager()->getFindTextTool();
    QAction* find = window.findChild<QAction*>("actionFind");
    QTRY_VERIFY(find->isEnabled());

    // The text is searched when the typing stops
    QTest::keyClicks(edit, "inkpage");
    QTRY_COMPARE(label->text(), QString("1/3"));
    QVERIFY(label->isVisible());
    QVERIFY(tool->isActive());

    // Enter and Shift+Enter
    QTest::keyClick(edit, Qt::Key_Return);
    QCOMPARE(label->text(), QString("2/3"));
    QTest::keyClick(edit, Qt::Key_Return, Qt::ShiftModifier);
    QCOMPARE(label->text(), QString("1/3"));

    // Arrow buttons, from the last result to the first one and back; the field keeps the focus
    edit->setFocus();
    QVERIFY(previousButton->isEnabled() && nextButton->isEnabled());
    QTest::mouseClick(nextButton, Qt::LeftButton);
    QCOMPARE(label->text(), QString("2/3"));
    QTest::mouseClick(previousButton, Qt::LeftButton);
    QCOMPARE(label->text(), QString("1/3"));
    QTest::mouseClick(previousButton, Qt::LeftButton);
    QCOMPARE(label->text(), QString("3/3"));
    QTest::mouseClick(nextButton, Qt::LeftButton);
    QCOMPARE(label->text(), QString("1/3"));
    QCOMPARE(window.focusWidget(), edit);

    // Options of the menu of the lens
    QVERIFY(window.findChild<QAction*>("actionSearchMenu"));
    QAction* caseSensitive = window.findChild<QAction*>("actionSearchCaseSensitive");
    QAction* wholeWords = window.findChild<QAction*>("actionSearchWholeWords");
    caseSensitive->trigger();
    QTRY_COMPARE(label->text(), QString("1/2"));
    wholeWords->trigger();
    QTRY_COMPARE(label->text(), QString("1/1"));
    caseSensitive->trigger();
    wholeWords->trigger();
    QTRY_COMPARE(label->text(), QString("1/3"));

    // Ctrl+F while the search is active selects the text, no box is shown
    find->trigger();
    QCOMPARE(edit->selectedText(), QString("inkpage"));
    for (QDialog* dialog : window.findChildren<QDialog*>())
    {
        QVERIFY(!dialog->isVisible());
    }

    // Another tool ends the search, Ctrl+F starts it again
    controller->getToolManager()->setActiveTool(nullptr);
    QVERIFY(!label->isVisible());
    QVERIFY(!previousButton->isEnabled() && !nextButton->isEnabled());
    find->trigger();
    QTRY_COMPARE(label->text(), QString("1/3"));
    QVERIFY(label->isVisible());

    // No result
    edit->setText("absent");
    QTRY_COMPARE(label->text(), QString("0/0"));
    QVERIFY(!previousButton->isEnabled() && !nextButton->isEnabled());

    // Escape ends the search
    QTest::keyClick(edit, Qt::Key_Escape);
    QVERIFY(edit->text().isEmpty());
    QVERIFY(!tool->isActive());
    QVERIFY(!label->isVisible());

    window.close();
}

void EditorMainWindowTest::authorNameUpgrade()
{
    // inkpage: the system user is the default author; the anonymous mode saved by an
    // older version (it was the default) is replaced once, a custom name is kept
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    auto readMode = [&directory](int settingsVersion, int mode)
    {
        const QString fileName = directory.filePath(QString("settings-%1-%2.ini").arg(settingsVersion).arg(mode));
        {
            QSettings settings(fileName, QSettings::IniFormat);
            settings.setValue("settingsVersion", settingsVersion);
            settings.setValue("Author/authorNameMode", mode);
            settings.setValue("Author/customAuthorName", "Reviewer");
        }
        QSettings settings(fileName, QSettings::IniFormat);
        PDFViewerSettings viewerSettings(nullptr);
        viewerSettings.readSettings(settings, pdf::PDFCMSSettings());
        return viewerSettings.getSettings().m_authorNameMode;
    };

    using Mode = pdf::PDFAuthorSettings::AuthorNameMode;
    QCOMPARE(PDFViewerSettings::Settings().m_authorNameMode, Mode::SystemUserName);
    QCOMPARE(readMode(1, int(Mode::Anonymous)), Mode::SystemUserName);
    QCOMPARE(readMode(1, int(Mode::CustomName)), Mode::CustomName);
    QCOMPARE(readMode(2, int(Mode::Anonymous)), Mode::Anonymous);
    QCOMPARE(readMode(2, int(Mode::SystemUserName)), Mode::SystemUserName);
}

void EditorMainWindowTest::sidebarPageKeptByModification()
{
    // The page mode of the document (here: outline) chooses the page of the sidebar when
    // the document is opened; a change of the background keeps the page chosen by the user
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fileName = directory.filePath("outline.pdf");
    {
        pdf::PDFDocumentBuilder builder;
        builder.appendPage(QRectF(0, 0, 595, 842));
        builder.appendPage(QRectF(0, 0, 595, 842));
        pdf::PDFOutlineItem root;
        QSharedPointer<pdf::PDFOutlineItem> chapter = QSharedPointer<pdf::PDFOutlineItem>::create();
        chapter->setTitle("Chapter");
        root.addChild(chapter);
        builder.setOutline(&root);
        pdf::PDFObjectFactory factory;
        factory.beginDictionary();
        factory.beginDictionaryItem("PageMode");
        factory << pdf::WrapName("UseOutlines");
        factory.endDictionaryItem();
        factory.endDictionary();
        builder.mergeTo(builder.getCatalogReference(), factory.takeObject());
        const pdf::PDFDocument document = builder.build();
        pdf::PDFDocumentWriter writer(nullptr);
        QVERIFY(writer.write(fileName, &document, false));
    }

    PDFEditorMainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    PDFProgramController* controller = window.getProgramController();
    controller->openDocument(fileName);
    QTRY_VERIFY(controller->getDocument());

    PDFSidebarWidget* sidebar = window.findChild<PDFSidebarWidget*>();
    QVERIFY(sidebar);
    QTRY_COMPARE(sidebar->getCurrentPage(), PDFSidebarWidget::Outline);

    sidebar->selectPage(PDFSidebarWidget::Thumbnails);
    QCOMPARE(sidebar->getCurrentPage(), PDFSidebarWidget::Thumbnails);

    const pdf::PDFDocument* before = controller->getDocument();
    QAction* graph = window.findChild<QAction*>("actionPageBackgroundGraph");
    QVERIFY(graph && graph->isEnabled());
    graph->trigger();
    QTRY_VERIFY(controller->getDocument() != before);
    QCOMPARE(sidebar->getCurrentPage(), PDFSidebarWidget::Thumbnails);

    // The modified document is not closed (it would ask to save the changes)
}

void EditorMainWindowTest::findActionWithoutMnemonics()
{
    // The box "Find action..." lists the actions without the mnemonic ("&Find" -> "Find"),
    // the name typed in it runs the action
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fileName = directory.filePath("pages.pdf");
    {
        pdf::PDFDocumentBuilder builder;
        for (int i = 0; i < 3; ++i)
        {
            builder.appendPage(QRectF(0, 0, 595, 842));
        }
        const pdf::PDFDocument document = builder.build();
        pdf::PDFDocumentWriter writer(nullptr);
        QVERIFY(writer.write(fileName, &document, false));
    }

    PDFEditorMainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    PDFProgramController* controller = window.getProgramController();
    controller->openDocument(fileName);
    QTRY_VERIFY(controller->getDocument());

    PDFActionComboBox* actionBox = window.findChild<PDFActionComboBox*>();
    QVERIFY(actionBox);

    // The box is not in the menu bar, the entry of the Help menu opens it in a dialog
    QVERIFY(!window.menuBar()->cornerWidget() || !window.menuBar()->cornerWidget()->findChild<PDFActionComboBox*>());
    QVERIFY(window.menuBar()->cornerWidget() != actionBox);
    QVERIFY(!actionBox->isVisible());
    QAction* findAction = window.findChild<QAction*>("actionFindAction");
    QVERIFY(findAction);
    findAction->trigger();
    QVERIFY(actionBox->isVisible());
    QAbstractItemModel* model = actionBox->completer()->model();
    QStringList names;
    for (int row = 0; row < model->rowCount(); ++row)
    {
        names << model->index(row, 0).data(Qt::DisplayRole).toString();
    }
    QVERIFY(names.contains("Find"));
    QVERIFY(names.contains("Go to document end"));
    for (const QString& name : names)
    {
        QVERIFY2(!QString(name).remove("&&").contains('&'), qPrintable(name));
    }

    QSpinBox* pageSpinBox = window.findChild<QSpinBox*>("pageNumberSpinBox");
    QVERIFY(pageSpinBox);
    QTRY_COMPARE(pageSpinBox->value(), 1);
    actionBox->setText("Go to document end");
    Q_EMIT actionBox->editingFinished();
    QTRY_COMPARE(pageSpinBox->value(), 3);
    QVERIFY(actionBox->text().isEmpty());
    QVERIFY(!actionBox->isVisible());

    window.close();
}

void EditorMainWindowTest::ocrQuickSettingsWidget()
{
    // Form of the default options of the simplified OCR
    PDFOCRQuickSettingsWidget widget(nullptr);
    QCOMPARE(widget.getSettings(), PDFOCRQuickSettings());

    QComboBox* language1 = widget.findChild<QComboBox*>("ocrQuickLanguage1ComboBox");
    QComboBox* language2 = widget.findChild<QComboBox*>("ocrQuickLanguage2ComboBox");
    QVERIFY(language1 && language2);
    QVERIFY(language1->itemText(0).startsWith("Automatic"));
    QCOMPARE(language2->itemText(0), QString("None"));

    // Settings in, the same settings out
    PDFOCRQuickSettings settings;
    settings.pageSize = PDFOCRQuickSettings::PageSize::A4;
    settings.dpi = 400;
    settings.pages = PDFOCRQuickSettings::PageScope::CurrentPage;
    settings.deskew = false;
    settings.compressImages = true;
    widget.setSettings(settings);
    QCOMPARE(widget.getSettings(), settings);

    // A resolution outside of the offered ones is kept
    settings.dpi = 350;
    widget.setSettings(settings);
    QCOMPARE(widget.getSettings().dpi, 350);

    // A language whose model is not installed is kept, with a warning
    settings.language2 = "xyz";
    widget.setSettings(settings);
    QCOMPARE(widget.getSettings().language2, QString("xyz"));
    QVERIFY(language2->currentText().contains("not installed"));
    QVERIFY(widget.getWarning().contains("xyz"));

    // A change of the form is signalled, a change by setSettings is not
    QSignalSpy changed(&widget, &PDFOCRQuickSettingsWidget::settingsChanged);
    widget.setSettings(PDFOCRQuickSettings());
    QCOMPARE(changed.count(), 0);
    QVERIFY(!widget.getWarning().contains("xyz"));
    QComboBox* resolution = widget.findChild<QComboBox*>("ocrQuickResolutionComboBox");
    resolution->setCurrentIndex(resolution->findData(600));
    QCOMPARE(changed.count(), 1);
    QCOMPARE(widget.getSettings().dpi, 600);

    // The languages offered depend on the model quality, the choice is kept
    widget.setSettings(settings);
    QComboBox* profile = widget.findChild<QComboBox*>("ocrQuickProfileComboBox");
    profile->setCurrentIndex(profile->findData(int(pdf::PDFOCRModelProfile::Best)));
    QCOMPARE(widget.getSettings().profile, pdf::PDFOCRModelProfile::Best);
    QCOMPARE(widget.getSettings().language2, QString("xyz"));
}

void EditorMainWindowTest::ocrPageOfOptions()
{
    // Tools > Options > OCR: the default options of Recognize Text are applied and saved
    PDFEditorMainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    bool hasForm = false;
    QTimer::singleShot(500, [&]()
    {
        QDialog* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog)
        {
            return;
        }

        PDFOCRQuickSettingsWidget* widget = dialog->findChild<PDFOCRQuickSettingsWidget*>();
        hasForm = widget != nullptr;
        if (widget)
        {
            QComboBox* resolution = widget->findChild<QComboBox*>("ocrQuickResolutionComboBox");
            resolution->setCurrentIndex(resolution->findData(400));
            widget->findChild<QCheckBox*>("ocrQuickDeskewCheckBox")->setChecked(false);
        }
        dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    window.findChild<QAction*>("actionOptions")->trigger();
    QVERIFY(hasForm);

    const PDFOCRQuickSettings& quick = window.getProgramController()->getSettings()->getSettings().m_ocrQuick;
    QCOMPARE(quick.dpi, 400);
    QVERIFY(!quick.deskew);

    window.close();

    QSettings savedSettings = settings();
    QCOMPARE(savedSettings.value("OCRQuick/dpi").toInt(), 400);
    QCOMPARE(savedSettings.value("OCRQuick/deskew").toBool(), false);
    savedSettings.remove("OCRQuick");
}

void EditorMainWindowTest::openFromMenu()
{
    // File > Open (the file dialog) opens the document; the action was also connected
    // to empty functions and it crashed with std::bad_function_call. The extension
    // in capitals (scanners, cameras) is accepted by the filter of the dialog.
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fileName = directory.filePath("SCAN.PDF");
    {
        pdf::PDFDocumentBuilder builder;
        builder.appendPage(QRectF(0, 0, 595, 842));
        const pdf::PDFDocument document = builder.build();
        pdf::PDFDocumentWriter writer(nullptr);
        QVERIFY(writer.write(fileName, &document, false));
    }
    PDFEditorMainWindow window;
    window.show();
    QStringList nameFilters;
    QTimer::singleShot(500, [&]()
    {
        QFileDialog* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
        QLineEdit* fileNameEdit = dialog ? dialog->findChild<QLineEdit*>("fileNameEdit") : nullptr;
        if (dialog)
        {
            nameFilters = dialog->nameFilters();
        }
        if (fileNameEdit)
        {
            // The path is typed in the dialog and confirmed by Enter
            fileNameEdit->setText(fileName);
            QTest::keyClick(fileNameEdit, Qt::Key_Return);
        }
        else if (dialog)
        {
            dialog->reject();
        }
    });
    window.findChild<QAction*>("actionOpen")->trigger();
    QTRY_VERIFY(window.getProgramController()->getDocument());
    QCOMPARE(window.getProgramController()->getDocument()->getCatalog()->getPageCount(), size_t(1));
    QCOMPARE(nameFilters, QStringList{ "PDF document (*.pdf *.PDF)" });
}

QTEST_MAIN(EditorMainWindowTest)

#include "tst_editormainwindowtest.moc"
