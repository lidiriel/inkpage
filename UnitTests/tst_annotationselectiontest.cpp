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

#include "pdfannotationmanipulator.h"
#include "pdfdocumentbuilder.h"
#include "pdfdrawwidget.h"
#include "pdfdrawspacecontroller.h"
#include "pdfwidgetannotation.h"
#include "pdfannotationgeometrydialog.h"
#include "pdfannotationpropertiesdialog.h"
#include "pdfwidgettool.h"
#include "pdfwidgetutils.h"
#include "pdfcms.h"
#include "pdfprogress.h"
#include "pdffile.h"
#include "pdfadvancedtools.h"
#include "pdfitemmodels.h"
#include "pdfdocumentreader.h"
#include "pdfdocumentwriter.h"

#include <QtTest>
#include <QAction>
#include <QClipboard>
#include <QMimeData>
#include <QMenu>
#include <QTimer>
#include <QPushButton>
#include <QDoubleSpinBox>
#include <QTextEdit>
#include <QPlainTextEdit>
#include <QSlider>
#include <QTextFrame>
#include <QLabel>
#include <QScopeGuard>

#include <map>
#include <set>
#include <functional>

using namespace pdf;

/// Tests of the annotation selection and of the interactive editing of the
/// selected annotations in the widget annotation manager (mouse selection,
/// rubber band, keyboard, clipboard, handles of the selection frame).
class AnnotationSelectionTest : public QObject
{
    Q_OBJECT

public:
    /// Called by QTEST_MAIN before the application is created. The test needs the platform
    /// offscreen also when it is not run by ctest (for example from Qt Creator) - the clipboard
    /// of Windows is shared with the other processes and it can be locked by them.
    static void initMain()
    {
        if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM"))
        {
            qputenv("QT_QPA_PLATFORM", "offscreen");
        }
    }

private slots:
    void initTestCase();
    void clickSelectsAnnotation();
    void modifierClickTogglesSelection();
    void rubberBandSelectsContainedAnnotations();
    void deleteKeyRemovesSelection();
    void escapeClearsSelection();
    void selectAllShortcut();
    void arrowKeysNudgeSelection();
    void clipboardRoundTrip();
    void cutRemovesAnnotations();
    void resizeHandleScalesSelection();
    void rotationHandleRotatesLine();
    void menuRotationAndFlip();
    void pointHandleMovesPolygonVertex();
    void shiftConstrainsPointDirection();
    void insertAndRemovePoints();
    void pointHandlesNeedSingleSelection();
    void lockedAnnotationIsNotTransformed();
    void dropFromAnotherDocumentInsertsCopy();
    void selectionSurvivesDocumentModification();
    void selectionApiIgnoresUnselectableAnnotations();
    void pointEditWithoutPageEntry();
    void selectingAnnotationOverLinkDoesNotActivateLink();
    void hiddenAnnotationAndReplyHaveMenu();
    void flipKeepsSideOfLeaderLines();
    void handleHasPrecedenceOverModifiers();
    void controlPressKeepsSelectionForDragging();
    void flipAndNudgeAfterViewRotation();
    void cutPreservesReplies();
    void cutSkipsLockedAnnotations();
    void measurementFollowsGeometry();
    void pointContextMenuHasPrecedence();
    void handlesFollowCapabilities();
    void rotationHandleOfSquareSnapsToRightAngle();
    void frameOfNoRotateAnnotation();
    void reviewPointDragNoRotate_data();
    void reviewPointDragNoRotate();
    void editsOfNoRotateAnnotation_data();
    void editsOfNoRotateAnnotation();
    void textBoxOfNoRotateCallout();
    void nudgeOnDifferentlyRotatedPages();
    void resizeSnapsToOtherAnnotation();
    void dragAndDropSnaps();
    void dragAndDropMovesTextBox();
    void interactionScope();
    void previewIsResultOfOperation();
    void thinShapeDoesNotBlockAnnotationsInside();
    void altClickCyclesOverlappingAnnotations();
    void textBoxOfCalloutIsResizedAlone();
    void calloutLineCanBeAddedAndRemoved();
    void markedLineEndsAndParts();
    void partsAreDrawnByMouse();
    void inkIsErasedAndItsPointsAreEdited();
    void handlesOfLongMarkupAreNearCursor();
    void replyIsWrittenInPopup();
    void doubleClickEditsAnnotation();
    void inlineTextFrameFitsItsText();
    void newInlineTextToolShowsTextCursor();
    void inlineTextIsNotResizedBelowItsText();
    void editedInlineTextKeepsItsSize();
    void inlineTextMenuHasNoPopupAndReply();
    void editDialogKeepsInlineTextSize();
    void doubleClickEditsInlineTextInPlace();
    void newInlineTextIsTypedInPlace();
    void verticalInlineText();
    void fontOfSelectedInlineTextIsChanged();
    void replyMenuEntryOpensPopup();
    void pastedTextBecomesInlineText();
    void imageAnnotationKeepsItsAppearance();
    void pastedImageBecomesImageAnnotation();
    void highlighterCreatesTranslucentInk();
    void inkIsDrawnAsSmoothCurve();
    void filledFreehandCurve();
    void filledPolylinePreview();
    void insertVerticalSpace();
    void insertVerticalSpaceOnRotatedPage();
    void eraserCutsStrokesOfTheNoteLayer();
    void strokeEraserRemovesWholeStrokes();
    void strokeEraserRemovesObjectsOfTheLayer();
    void eraserIgnoresHiddenNoteLayer();
    void penKeepsEveryPreciseMove();
    void annotationIsHiddenWithItsLayer();
    void drawingToolsPutTheirAnnotationsInTheNoteLayer();
    void layerStatesFollowTheModifiedDocument();
    void layersAreRenamedPrintedMovedAndRemoved();
    void activeLayerGetsTheNewAnnotations();
    void layerModelShowsTheLayers();
    void layerModelShowsTheLayersOfAnOpenedFile();
    void layerModelShowsTheLayersOfAnOpenedFile_data();
    void layerModelShowsTheLayersOfASavedFile();
    void colorOfInlineTextChangesItsText();
    void attachedFileIsReplaced();
    void pointSnapsToOtherAnnotation();
    void alignAndDistribute();
    void keyboardEditsPoints();
    void copyToPagesAndPasteInPlace();
    void commonProperties();
    void annotationRectangleTransformsGeometry();
    void geometryDialog();
    void geometryDialogReferencePointAndSegments();
    void geometryDialogFromMenu();
    void editWindowChangesShape();
    void polylineCanBeFilled();
    void noteWindowEditsComment();
    void annotationsWithoutPropertiesHaveNoEdit();
    void selectionIsDrawn();

private:
    QTemporaryDir m_settingsDirectory;
};

/// Widget with the annotation manager and a document. Modified documents emitted
/// by the manager are applied the same way as the application does it - the new
/// document replaces the old one and it is set to all components.
struct SelectionFixture
{
    PDFDocumentPointer document;
    PDFCMSManager cms{ nullptr };
    PDFProgress progress{ nullptr };
    PDFWidget widget{ &cms, RendererEngine::QPainter, nullptr };
    PDFWidgetAnnotationManager annotations{ widget.getDrawWidgetProxy(), nullptr };
    std::array<QAction, 9> actions;
    PDFToolManager tools{ widget.getDrawWidgetProxy(),
        { &actions[0], &actions[1], &actions[2], &actions[3], &actions[4], &actions[5],
          &actions[6], &actions[7], &actions[8] }, nullptr, &widget };
    int modificationCount = 0;

    explicit SelectionFixture(PDFDocument initialDocument) :
        document(new PDFDocument(std::move(initialDocument)))
    {
        widget.resize(800, 800);
        widget.getDrawWidget()->getWidget()->resize(800, 800);
        widget.setAnnotationManager(&annotations);
        widget.setToolManager(&tools);
        widget.getDrawWidgetProxy()->setProgress(&progress);
        apply(PDFModifiedDocument(document, nullptr));

        QObject::connect(&annotations, &PDFWidgetAnnotationManager::documentModified, &annotations, [this](const PDFModifiedDocument& modified)
        {
            ++modificationCount;
            PDFDocumentPointer oldDocument = document;
            document = modified;
            apply(PDFModifiedDocument(document, nullptr, modified.getFlags()));
        });
    }

    ~SelectionFixture()
    {
        tools.setDocument(PDFModifiedDocument());
        annotations.setDocument(PDFModifiedDocument());
        widget.setDocument(PDFModifiedDocument(), {});
        widget.setAnnotationManager(nullptr);
        widget.setToolManager(nullptr);
    }

    void apply(PDFModifiedDocument modified)
    {
        widget.setDocument(modified, {});
        annotations.setDocument(modified);
        tools.setDocument(modified);
    }

    QTransform pageToDevice() const
    {
        const PDFWidgetSnapshot snapshot = widget.getDrawWidgetProxy()->getSnapshot();
        return snapshot.items.empty() ? QTransform() : snapshot.items.front().pageToDeviceMatrix;
    }

    QPoint device(const QPointF& pagePoint) const
    {
        return pageToDevice().map(pagePoint).toPoint();
    }

    bool press(QPoint position, Qt::KeyboardModifiers modifiers = Qt::NoModifier, Qt::MouseButton button = Qt::LeftButton)
    {
        QMouseEvent event(QEvent::MouseButtonPress, position, widget.mapToGlobal(position), button, button, modifiers);
        event.ignore();
        annotations.mousePressEvent(&widget, &event);
        return event.isAccepted();
    }

    bool move(QPoint position, Qt::KeyboardModifiers modifiers = Qt::NoModifier, Qt::MouseButtons buttons = Qt::LeftButton)
    {
        QMouseEvent event(QEvent::MouseMove, position, widget.mapToGlobal(position), Qt::NoButton, buttons, modifiers);
        event.ignore();
        annotations.mouseMoveEvent(&widget, &event);
        return event.isAccepted();
    }

    bool release(QPoint position, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
    {
        QMouseEvent event(QEvent::MouseButtonRelease, position, widget.mapToGlobal(position), Qt::LeftButton, Qt::NoButton, modifiers);
        event.ignore();
        annotations.mouseReleaseEvent(&widget, &event);
        return event.isAccepted();
    }

    bool click(QPoint position, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
    {
        const bool accepted = press(position, modifiers);
        release(position, modifiers);
        return accepted;
    }

    bool key(int key, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
    {
        QKeyEvent event(QEvent::KeyPress, key, modifiers);
        event.ignore();
        annotations.keyPressEvent(&widget, &event);
        return event.isAccepted();
    }

    QRectF rectangle(PDFObjectReference annotation) const
    {
        PDFDocumentDataLoaderDecorator loader(document.data());
        const PDFDictionary* dictionary = document->getDictionaryFromObject(document->getObjectByReference(annotation));
        return dictionary ? loader.readRectangle(dictionary->get("Rect"), QRectF()).normalized() : QRectF();
    }

    std::vector<PDFReal> numbers(PDFObjectReference annotation, const char* key) const
    {
        PDFDocumentDataLoaderDecorator loader(document.data());
        const PDFDictionary* dictionary = document->getDictionaryFromObject(document->getObjectByReference(annotation));
        return dictionary ? loader.readNumberArrayFromDictionary(dictionary, key) : std::vector<PDFReal>();
    }

    std::vector<PDFObjectReference> pageAnnotations(size_t pageIndex = 0) const
    {
        return document->getCatalog()->getPage(pageIndex)->getAnnotations();
    }

    PDFObject entry(PDFObjectReference annotation, const char* key) const
    {
        const PDFDictionary* dictionary = document->getDictionaryFromObject(document->getObjectByReference(annotation));
        return dictionary ? dictionary->get(key) : PDFObject();
    }

    QString contents(PDFObjectReference annotation) const
    {
        const PDFAnnotationPtr parsedAnnotation = PDFAnnotation::parse(&document->getStorage(), annotation);
        return parsedAnnotation ? parsedAnnotation->getContents() : QString();
    }

    /// Rectangle, in which the annotation is displayed (device coordinates). It respects
    /// the flags of the annotation the same way, as the renderer does.
    QRectF displayedRectangle(PDFObjectReference annotation, size_t pageIndex = 0) const
    {
        const PDFAnnotationPtr parsedAnnotation = PDFAnnotation::parse(&document->getStorage(), annotation);
        QRectF annotationRectangle = parsedAnnotation->getRectangle();
        const QTransform matrix = annotations.prepareTransformations(pageToDevice(), const_cast<PDFWidget*>(&widget), parsedAnnotation->getEffectiveFlags(),
                                                                     document->getCatalog()->getPage(pageIndex), annotationRectangle);
        return matrix.mapRect(annotationRectangle).normalized();
    }

    /// Calls the function, which shows a context menu, and returns the actions of the
    /// menu (text and enabled state). The menu is closed at once. If no menu is shown,
    /// then empty map is returned.
    static std::map<QString, bool> menuActions(const std::function<void()>& showMenu)
    {
        std::map<QString, bool> result;

        QTimer timer;
        QObject::connect(&timer, &QTimer::timeout, [&result]()
        {
            if (QMenu* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget()))
            {
                for (const QAction* action : menu->actions())
                {
                    if (!action->isSeparator())
                    {
                        result[action->text()] = action->isEnabled();
                    }
                }
                menu->close();
            }
        });
        timer.start(1);
        showMenu();
        timer.stop();

        return result;
    }

    /// Shows the menu, triggers its action with the text, and lets the function to operate the
    /// modal dialogs opened by the action (the function is called once for each dialog, a dialog
    /// without a function is rejected). Returns true, if the action has been triggered.
    static bool triggerMenuAction(const std::function<void()>& showMenu, const QString& text, const std::function<void(QDialog*)>& onDialog)
    {
        bool isTriggered = false;
        bool isMenuHandled = false;
        std::set<QDialog*> handledDialogs;

        QTimer timer;
        QObject::connect(&timer, &QTimer::timeout, [&]()
        {
            // The popup window of an annotation is a dialog, which is a popup widget
            QDialog* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (!dialog)
            {
                dialog = qobject_cast<QDialog*>(QApplication::activePopupWidget());
            }

            if (dialog)
            {
                if (handledDialogs.insert(dialog).second)
                {
                    if (onDialog)
                    {
                        onDialog(dialog);
                    }
                    else
                    {
                        dialog->reject();
                    }
                }
                return;
            }

            QMenu* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
            if (menu && !isMenuHandled)
            {
                isMenuHandled = true;

                // The action can be in a submenu
                QList<QAction*> actions = menu->actions();
                for (qsizetype i = 0; i < actions.size(); ++i)
                {
                    if (actions[i]->menu())
                    {
                        actions.append(actions[i]->menu()->actions());
                    }
                }

                for (QAction* action : actions)
                {
                    if (action->text() == text && action->isEnabled())
                    {
                        // A timer is not activated again, until its slot returns, so the action (which
                        // opens a modal dialog operated by this timer) is triggered by another timer
                        isTriggered = true;
                        QTimer::singleShot(0, menu, [menu, action]()
                        {
                            action->trigger();
                            menu->close();
                        });
                        return;
                    }
                }

                menu->close();
            }
        });
        timer.start(1);
        showMenu();
        timer.stop();

        return isTriggered;
    }

    static void setEntry(PDFDocumentBuilder& builder, PDFObjectReference reference, const char* key, PDFObject value)
    {
        PDFObjectFactory factory;
        factory.beginDictionary();
        factory.beginDictionaryItem(key);
        factory << value;
        factory.endDictionaryItem();
        factory.endDictionary();
        builder.mergeTo(reference, factory.takeObject());
    }

    static bool fuzzyCompare(const QRectF& left, const QRectF& right, qreal tolerance = 0.5)
    {
        const bool result = std::abs(left.left() - right.left()) <= tolerance &&
                            std::abs(left.top() - right.top()) <= tolerance &&
                            std::abs(left.width() - right.width()) <= tolerance &&
                            std::abs(left.height() - right.height()) <= tolerance;
        if (!result)
        {
            qWarning() << "Rectangles differ:" << left << right;
        }
        return result;
    }
};

/// Document with two squares, the first one at (50, 50, 60, 40), the second one at (150, 150, 40, 40)
struct TwoSquares
{
    PDFObjectReference page;
    PDFObjectReference first;
    PDFObjectReference second;
    PDFDocument document;

    TwoSquares()
    {
        PDFDocumentBuilder builder;
        page = builder.appendPage(QRectF(0, 0, 300, 300));
        first = builder.createAnnotationSquare(page, QRectF(50, 50, 60, 40), 1.0, Qt::yellow, Qt::black, "First", "Subject", "First contents");
        second = builder.createAnnotationSquare(page, QRectF(150, 150, 40, 40), 1.0, Qt::green, Qt::black, "Second", "Subject", "Second contents");
        document = builder.build();
    }
};

void AnnotationSelectionTest::initTestCase()
{
    QVERIFY(m_settingsDirectory.isValid());
    QCoreApplication::setOrganizationName("PDF4QT-Tests");
    QCoreApplication::setApplicationName("AnnotationSelection");
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDirectory.path());
}

void AnnotationSelectionTest::clickSelectsAnnotation()
{
    TwoSquares squares;
    SelectionFixture fixture(squares.document);
    QSignalSpy selectionChanges(&fixture.annotations, &PDFWidgetAnnotationManager::selectionChanged);

    QVERIFY(!fixture.annotations.hasSelection());

    // Click on the first square selects it
    QVERIFY(fixture.click(fixture.device(QPointF(80, 70))));
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ squares.first });
    QVERIFY(fixture.annotations.isAnnotationSelected(squares.first));
    QCOMPARE(selectionChanges.count(), 1);

    // Click on the second square replaces the selection
    QVERIFY(fixture.click(fixture.device(QPointF(170, 170))));
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ squares.second });

    // Click on an empty area clears the selection (inkpage: the event is accepted, a drag
    // from an empty area selects by a rubber band, it does not move the pages)
    QVERIFY(fixture.click(fixture.device(QPointF(250, 20))));
    QVERIFY(!fixture.annotations.hasSelection());
    QCOMPARE(fixture.modificationCount, 0);
}

void AnnotationSelectionTest::modifierClickTogglesSelection()
{
    TwoSquares squares;
    SelectionFixture fixture(squares.document);

    QVERIFY(fixture.click(fixture.device(QPointF(80, 70))));
    QVERIFY(fixture.click(fixture.device(QPointF(170, 170)), Qt::ControlModifier));
    QVERIFY(fixture.annotations.getSelectedAnnotations() == (std::vector<PDFObjectReference>{ squares.first, squares.second }));

    // Shift works the same way as Ctrl
    QVERIFY(fixture.click(fixture.device(QPointF(80, 70)), Qt::ShiftModifier));
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ squares.second });

    // Modifier click on an empty area keeps the selection
    QVERIFY(fixture.click(fixture.device(QPointF(250, 20)), Qt::ControlModifier));
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ squares.second });
}

void AnnotationSelectionTest::rubberBandSelectsContainedAnnotations()
{
    TwoSquares squares;
    SelectionFixture fixture(squares.document);

    // Rectangle containing only the first square
    QVERIFY(fixture.press(fixture.device(QPointF(40, 40)), Qt::ControlModifier));
    QVERIFY(fixture.move(fixture.device(QPointF(120, 100)), Qt::ControlModifier));
    QVERIFY(fixture.release(fixture.device(QPointF(120, 100)), Qt::ControlModifier));
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ squares.first });

    // inkpage: without modifier, the rubber band replaces the selection
    QVERIFY(fixture.press(fixture.device(QPointF(140, 140))));
    QVERIFY(fixture.move(fixture.device(QPointF(250, 250))));
    QVERIFY(fixture.release(fixture.device(QPointF(250, 250))));
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ squares.second });
    fixture.annotations.setSelectedAnnotations({ squares.first });

    // Rectangle, which intersects the second square only partially, does not select it,
    // the selection is additive
    QVERIFY(fixture.press(fixture.device(QPointF(140, 140)), Qt::ControlModifier));
    QVERIFY(fixture.move(fixture.device(QPointF(170, 170)), Qt::ControlModifier));
    QVERIFY(fixture.release(fixture.device(QPointF(170, 170)), Qt::ControlModifier));
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ squares.first });

    // Rectangle containing both squares
    QVERIFY(fixture.press(fixture.device(QPointF(10, 10)), Qt::ShiftModifier));
    QVERIFY(fixture.move(fixture.device(QPointF(250, 250)), Qt::ShiftModifier));
    QVERIFY(fixture.release(fixture.device(QPointF(250, 250)), Qt::ShiftModifier));
    QCOMPARE(fixture.annotations.getSelectedAnnotations().size(), size_t(2));
    QVERIFY(fixture.annotations.isAnnotationSelected(squares.first));
    QVERIFY(fixture.annotations.isAnnotationSelected(squares.second));
    QCOMPARE(fixture.modificationCount, 0);
}

void AnnotationSelectionTest::deleteKeyRemovesSelection()
{
    TwoSquares squares;
    SelectionFixture fixture(squares.document);

    // Nothing is selected and nothing is under the cursor - the key is not consumed
    QVERIFY(!fixture.key(Qt::Key_Delete));
    QCOMPARE(fixture.modificationCount, 0);

    fixture.annotations.setSelectedAnnotations({ squares.first, squares.second });
    QVERIFY(fixture.key(Qt::Key_Delete));
    QCOMPARE(fixture.modificationCount, 1);
    QVERIFY(fixture.pageAnnotations().empty());
    QVERIFY(!fixture.annotations.hasSelection());
}

void AnnotationSelectionTest::escapeClearsSelection()
{
    TwoSquares squares;
    SelectionFixture fixture(squares.document);

    QVERIFY(!fixture.key(Qt::Key_Escape));
    fixture.annotations.setSelectedAnnotations({ squares.first });
    QVERIFY(fixture.key(Qt::Key_Escape));
    QVERIFY(!fixture.annotations.hasSelection());
}

void AnnotationSelectionTest::selectAllShortcut()
{
    TwoSquares squares;
    SelectionFixture fixture(squares.document);

    QKeyEvent shortcutOverride(QEvent::ShortcutOverride, Qt::Key_A, Qt::ControlModifier);
    shortcutOverride.ignore();
    fixture.annotations.shortcutOverrideEvent(&fixture.widget, &shortcutOverride);
    QVERIFY(shortcutOverride.isAccepted());

    QVERIFY(fixture.key(Qt::Key_A, Qt::ControlModifier));
    QCOMPARE(fixture.annotations.getSelectedAnnotations().size(), size_t(2));

    fixture.annotations.clearSelection();
    QVERIFY(!fixture.annotations.hasSelection());
}

void AnnotationSelectionTest::arrowKeysNudgeSelection()
{
    TwoSquares squares;
    SelectionFixture fixture(squares.document);
    const QRectF original = fixture.rectangle(squares.first);

    fixture.annotations.setSelectedAnnotations({ squares.first });

    // Right arrow moves by one point to the right, up arrow moves up on the screen
    // (which is the positive direction of the y axis of the page)
    QVERIFY(fixture.key(Qt::Key_Right));
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(squares.first), original.translated(1.0, 0.0), 0.05));
    QVERIFY(fixture.key(Qt::Key_Up));
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(squares.first), original.translated(1.0, 1.0), 0.05));
    QVERIFY(fixture.key(Qt::Key_Left, Qt::ShiftModifier));
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(squares.first), original.translated(-9.0, 1.0), 0.05));
    QVERIFY(fixture.key(Qt::Key_Down, Qt::ShiftModifier));
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(squares.first), original.translated(-9.0, -9.0), 0.05));
    QCOMPARE(fixture.modificationCount, 4);

    // Selection survives the modifications
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ squares.first });

    // The second square is untouched
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(squares.second), QRectF(150, 150, 40, 40)));
}

void AnnotationSelectionTest::clipboardRoundTrip()
{
    TwoSquares squares;
    SelectionFixture fixture(squares.document);

    QApplication::clipboard()->clear(QClipboard::Clipboard);
    QVERIFY(!fixture.annotations.canPasteAnnotations());

    // Copy shortcut is claimed only when something is selected
    QKeyEvent copyOverride(QEvent::ShortcutOverride, Qt::Key_C, Qt::ControlModifier);
    copyOverride.ignore();
    fixture.annotations.shortcutOverrideEvent(&fixture.widget, &copyOverride);
    QVERIFY(!copyOverride.isAccepted());

    fixture.annotations.setSelectedAnnotations({ squares.first });
    copyOverride.ignore();
    fixture.annotations.shortcutOverrideEvent(&fixture.widget, &copyOverride);
    QVERIFY(copyOverride.isAccepted());

    QVERIFY(fixture.key(Qt::Key_C, Qt::ControlModifier));
    QVERIFY(fixture.annotations.canPasteAnnotations());
    const QMimeData* mimeData = QApplication::clipboard()->mimeData(QClipboard::Clipboard);
    QVERIFY(mimeData);
    QVERIFY(mimeData->hasFormat(PDFAnnotationManipulator::getMimeType()));
    QCOMPARE(mimeData->text(), QString("First contents"));
    QCOMPARE(fixture.modificationCount, 0);

    // Paste at a position - the pasted copy is centered at the position and selected
    const QRectF original = fixture.rectangle(squares.first);
    fixture.annotations.pasteAnnotations(fixture.device(QPointF(200, 60)));
    QCOMPARE(fixture.modificationCount, 1);
    QCOMPARE(fixture.pageAnnotations().size(), size_t(3));

    const std::vector<PDFObjectReference> selection = fixture.annotations.getSelectedAnnotations();
    QCOMPARE(selection.size(), size_t(1));
    QVERIFY(selection.front() != squares.first);
    QVERIFY(selection.front() != squares.second);
    QRectF expected = original;
    expected.moveCenter(QPointF(200, 60));
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(selection.front()), expected));

    // Paste without a position keeps the original coordinates
    fixture.annotations.pasteAnnotations(std::nullopt);
    QCOMPARE(fixture.pageAnnotations().size(), size_t(4));
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(fixture.annotations.getSelectedAnnotations().front()), original));

    // Paste near the page border keeps the annotation inside the page
    fixture.annotations.pasteAnnotations(fixture.device(QPointF(298, 2)));
    const QRectF clamped = fixture.rectangle(fixture.annotations.getSelectedAnnotations().front());
    QVERIFY(clamped.right() <= 300.0 + 0.01);
    QVERIFY(clamped.top() >= -0.01);
    QVERIFY(SelectionFixture::fuzzyCompare(QRectF(QPointF(), clamped.size()), QRectF(QPointF(), original.size())));

    // The original annotation is untouched
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(squares.first), original));
    QApplication::clipboard()->clear(QClipboard::Clipboard);
}

void AnnotationSelectionTest::cutRemovesAnnotations()
{
    TwoSquares squares;
    SelectionFixture fixture(squares.document);
    QApplication::clipboard()->clear(QClipboard::Clipboard);

    fixture.annotations.setSelectedAnnotations({ squares.second });
    QVERIFY(fixture.key(Qt::Key_X, Qt::ControlModifier));
    QCOMPARE(fixture.modificationCount, 1);
    QVERIFY(fixture.pageAnnotations() == std::vector<PDFObjectReference>{ squares.first });
    QVERIFY(!fixture.annotations.hasSelection());
    QVERIFY(fixture.annotations.canPasteAnnotations());

    // Paste the annotation back using the keyboard
    QVERIFY(fixture.key(Qt::Key_V, Qt::ControlModifier));
    QCOMPARE(fixture.modificationCount, 2);
    QCOMPARE(fixture.pageAnnotations().size(), size_t(2));
    QCOMPARE(fixture.annotations.getSelectedAnnotations().size(), size_t(1));
    QApplication::clipboard()->clear(QClipboard::Clipboard);
}

void AnnotationSelectionTest::resizeHandleScalesSelection()
{
    TwoSquares squares;
    SelectionFixture fixture(squares.document);
    const QRectF original = fixture.rectangle(squares.first);
    fixture.annotations.setSelectedAnnotations({ squares.first });

    // Bottom right handle of the selection frame (on the screen)
    const QTransform pageToDevice = fixture.pageToDevice();
    const QRectF frame = pageToDevice.mapRect(original);
    const QPoint handle = frame.bottomRight().toPoint();
    const QPoint target = handle + QPoint(40, 20);

    QVERIFY(fixture.press(handle));
    QVERIFY(fixture.move(target));
    QVERIFY(fixture.release(target));
    QCOMPARE(fixture.modificationCount, 1);

    // New rectangle corresponds to the new frame
    bool invertible = false;
    const QTransform deviceToPage = pageToDevice.inverted(&invertible);
    QVERIFY(invertible);
    const QRectF expected = deviceToPage.mapRect(QRectF(frame.topLeft(), QPointF(target))).normalized();
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(squares.first), expected, 1.0));
    QVERIFY(fixture.annotations.isAnnotationSelected(squares.first));

    // Handle cannot be dragged over the opposite side of the frame
    const QRectF resizedFrame = pageToDevice.mapRect(fixture.rectangle(squares.first));
    const QPoint topLeftHandle = resizedFrame.topLeft().toPoint();
    const QPoint beyond = resizedFrame.bottomRight().toPoint() + QPoint(30, 30);
    QVERIFY(fixture.press(topLeftHandle));
    QVERIFY(fixture.move(beyond));
    QVERIFY(fixture.release(beyond));
    QCOMPARE(fixture.modificationCount, 2);
    const QRectF minimal = fixture.rectangle(squares.first);
    QVERIFY(minimal.isValid());
    QVERIFY(minimal.width() < 10.0);
    QVERIFY(minimal.height() < 10.0);
}

void AnnotationSelectionTest::rotationHandleRotatesLine()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference line = builder.createAnnotationLine(page, QRectF(0, 0, 200, 100), QPointF(100, 150), QPointF(200, 150), 1.0, Qt::red, Qt::blue,
                                                                 "Title", "Subject", "Contents", AnnotationLineEnding::None, AnnotationLineEnding::None);
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ line });

    const QTransform pageToDevice = fixture.pageToDevice();
    const QRectF frame = pageToDevice.mapRect(fixture.rectangle(line));
    const int rotationHandleDistance = PDFWidgetUtils::scaleDPI_x(&fixture.widget, 24);
    const QPointF center = frame.center();
    const QPoint handle = QPointF(center.x(), frame.top() - rotationHandleDistance).toPoint();

    // Rotate by 90 degrees clockwise - the handle above the frame is dragged to the
    // right of the frame (with the same distance from the center)
    const qreal radius = center.y() - handle.y();
    const QPoint target = QPointF(center.x() + radius, center.y()).toPoint();

    QVERIFY(fixture.press(handle));
    QVERIFY(fixture.move(target, Qt::ShiftModifier));
    QVERIFY(fixture.release(target, Qt::ShiftModifier));
    QCOMPARE(fixture.modificationCount, 1);

    // Horizontal line becomes vertical, the left end point goes up
    const std::vector<PDFReal> numbers = fixture.numbers(line, "L");
    QCOMPARE(numbers.size(), size_t(4));
    QVERIFY(std::abs(numbers[0] - numbers[2]) < 0.5);
    QVERIFY(std::abs(numbers[1] - 200.0) < 0.5);
    QVERIFY(std::abs(numbers[3] - 100.0) < 0.5);
    QVERIFY(std::abs(numbers[0] - 150.0) < 0.5);
}

void AnnotationSelectionTest::menuRotationAndFlip()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(100, 100, 50, 30), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    const PDFObjectReference line = builder.createAnnotationLine(page, QRectF(0, 0, 300, 300), QPointF(10, 20), QPointF(60, 20), 1.0, Qt::red, Qt::blue,
                                                                 "Title", "Subject", "Contents", AnnotationLineEnding::None, AnnotationLineEnding::None);
    SelectionFixture fixture(builder.build());

    // Nothing selected - nothing happens
    fixture.annotations.rotateSelectedAnnotations(90.0);
    QCOMPARE(fixture.modificationCount, 0);

    // Rotation of the square around its center swaps the size
    fixture.annotations.setSelectedAnnotations({ square });
    fixture.annotations.rotateSelectedAnnotations(90.0);
    QCOMPARE(fixture.modificationCount, 1);
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(square), QRectF(110, 90, 30, 50)));

    // Clockwise rotation of the line: the left end point goes to the top
    fixture.annotations.setSelectedAnnotations({ line });
    fixture.annotations.rotateSelectedAnnotations(90.0);
    std::vector<PDFReal> numbers = fixture.numbers(line, "L");
    QCOMPARE(numbers.size(), size_t(4));
    QVERIFY(std::abs(numbers[0] - 35.0) < 0.01);
    QVERIFY(std::abs(numbers[1] - 45.0) < 0.01);
    QVERIFY(std::abs(numbers[2] - 35.0) < 0.01);
    QVERIFY(std::abs(numbers[3] + 5.0) < 0.01);

    // Vertical flip on the screen mirrors the y coordinates around the center
    fixture.annotations.flipSelectedAnnotations(Qt::Vertical);
    numbers = fixture.numbers(line, "L");
    QVERIFY(std::abs(numbers[1] + 5.0) < 0.01);
    QVERIFY(std::abs(numbers[3] - 45.0) < 0.01);

    // Horizontal flip does not change a vertical line
    fixture.annotations.flipSelectedAnnotations(Qt::Horizontal);
    const std::vector<PDFReal> flipped = fixture.numbers(line, "L");
    for (size_t i = 0; i < 4; ++i)
    {
        QVERIFY(std::abs(flipped[i] - numbers[i]) < 0.01);
    }
    QCOMPARE(fixture.modificationCount, 4);
}

void AnnotationSelectionTest::pointHandleMovesPolygonVertex()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const QPolygonF triangle = { QPointF(50, 50), QPointF(150, 50), QPointF(100, 150) };
    const PDFObjectReference polygon = builder.createAnnotationPolygon(page, triangle, 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ polygon });

    // The vertex is close to the corner of the selection frame, the point handle wins
    const QPoint handle = fixture.device(QPointF(150, 50));
    const QPoint target = fixture.device(QPointF(220, 90));
    QVERIFY(fixture.press(handle));
    QVERIFY(fixture.move(target));
    QVERIFY(fixture.release(target));
    QCOMPARE(fixture.modificationCount, 1);

    std::vector<PDFReal> vertices = fixture.numbers(polygon, "Vertices");
    QCOMPARE(vertices.size(), size_t(6));
    QVERIFY(std::abs(vertices[0] - 50.0) < 0.01);
    QVERIFY(std::abs(vertices[1] - 50.0) < 0.01);
    QVERIFY(std::abs(vertices[2] - 220.0) < 0.5);
    QVERIFY(std::abs(vertices[3] - 90.0) < 0.5);
    QVERIFY(std::abs(vertices[4] - 100.0) < 0.01);
    QVERIFY(std::abs(vertices[5] - 150.0) < 0.01);
    QVERIFY(fixture.rectangle(polygon).contains(QPointF(219, 90)));
    QVERIFY(fixture.annotations.isAnnotationSelected(polygon));

    // A click on the handle without a movement does not modify the document
    QVERIFY(fixture.click(fixture.device(QPointF(100, 150))));
    QCOMPARE(fixture.modificationCount, 1);

    // Escape cancels the dragging
    QVERIFY(fixture.press(fixture.device(QPointF(100, 150))));
    QVERIFY(fixture.move(fixture.device(QPointF(10, 10))));
    QVERIFY(fixture.key(Qt::Key_Escape));
    fixture.release(fixture.device(QPointF(10, 10)));
    QCOMPARE(fixture.modificationCount, 1);
    QVERIFY(fixture.annotations.isAnnotationSelected(polygon));
}

void AnnotationSelectionTest::shiftConstrainsPointDirection()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference line = builder.createAnnotationLine(page, QRectF(0, 0, 300, 300), QPointF(100, 150), QPointF(200, 150), 1.0, Qt::red, Qt::blue,
                                                                 "Title", "Subject", "Contents", AnnotationLineEnding::None, AnnotationLineEnding::None);
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ line });

    // The end point is dragged roughly in the diagonal direction, Shift makes it exact
    const QPoint handle = fixture.device(QPointF(200, 150));
    const QPoint target = fixture.device(QPointF(180, 226));
    QVERIFY(fixture.press(handle));
    QVERIFY(fixture.move(target, Qt::ShiftModifier));
    QVERIFY(fixture.release(target, Qt::ShiftModifier));
    QCOMPARE(fixture.modificationCount, 1);

    const std::vector<PDFReal> numbers = fixture.numbers(line, "L");
    QCOMPARE(numbers.size(), size_t(4));
    QVERIFY(std::abs(numbers[0] - 100.0) < 0.01);
    QVERIFY(std::abs(numbers[1] - 150.0) < 0.01);
    QVERIFY(std::abs((numbers[2] - 100.0) - (numbers[3] - 150.0)) < 0.01);
    QVERIFY(std::abs(numbers[2] - 178.0) < 1.5);
}

void AnnotationSelectionTest::insertAndRemovePoints()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const QPolygonF triangle = { QPointF(50, 50), QPointF(150, 50), QPointF(100, 150) };
    const PDFObjectReference polygon = builder.createAnnotationPolygon(page, triangle, 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    const PDFObjectReference line = builder.createAnnotationLine(page, QRectF(0, 0, 300, 300), QPointF(100, 250), QPointF(200, 250), 1.0, Qt::red, Qt::blue,
                                                                 "Title", "Subject", "Contents", AnnotationLineEnding::None, AnnotationLineEnding::None);
    SelectionFixture fixture(builder.build());

    // Triangle cannot lose a point
    QVERIFY(!fixture.annotations.removeAnnotationPoint(polygon, 0));
    QCOMPARE(fixture.modificationCount, 0);

    // Insert a point into the last segment (from the last point to the first one)
    QVERIFY(fixture.annotations.insertAnnotationPoint(polygon, 2, QPointF(60, 110)));
    QVERIFY(!fixture.annotations.insertAnnotationPoint(polygon, 4, QPointF(60, 110)));
    QCOMPARE(fixture.modificationCount, 1);
    std::vector<PDFReal> vertices = fixture.numbers(polygon, "Vertices");
    QCOMPARE(vertices.size(), size_t(8));
    QVERIFY(std::abs(vertices[6] - 60.0) < 0.01);
    QVERIFY(std::abs(vertices[7] - 110.0) < 0.01);

    QVERIFY(fixture.annotations.removeAnnotationPoint(polygon, 1));
    QVERIFY(!fixture.annotations.removeAnnotationPoint(polygon, 7));
    QCOMPARE(fixture.modificationCount, 2);
    vertices = fixture.numbers(polygon, "Vertices");
    QCOMPARE(vertices.size(), size_t(6));
    QVERIFY(std::abs(vertices[2] - 100.0) < 0.01);
    QVERIFY(std::abs(vertices[3] - 150.0) < 0.01);

    QVERIFY(fixture.annotations.moveAnnotationPoint(polygon, 0, QPointF(40, 45)));
    QVERIFY(!fixture.annotations.moveAnnotationPoint(polygon, 3, QPointF(40, 45)));
    vertices = fixture.numbers(polygon, "Vertices");
    QVERIFY(std::abs(vertices[0] - 40.0) < 0.01);
    QVERIFY(std::abs(vertices[1] - 45.0) < 0.01);
    QCOMPARE(fixture.modificationCount, 3);

    // Number of points of a line is fixed
    QVERIFY(!fixture.annotations.insertAnnotationPoint(line, 0, QPointF(150, 260)));
    QVERIFY(!fixture.annotations.removeAnnotationPoint(line, 0));
    QVERIFY(fixture.annotations.moveAnnotationPoint(line, 1, QPointF(250, 280)));
    QCOMPARE(fixture.modificationCount, 4);
}

void AnnotationSelectionTest::pointHandlesNeedSingleSelection()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const QPolygonF triangle = { QPointF(50, 50), QPointF(150, 50), QPointF(100, 150) };
    const PDFObjectReference polygon = builder.createAnnotationPolygon(page, triangle, 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(200, 200, 40, 40), 1.0, Qt::green, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ polygon, square });

    // With two selected annotations, there are no point handles - the press in the
    // top vertex of the triangle (far from the handles of the common frame) is
    // an ordinary press on the annotation
    const QPoint vertex = fixture.device(QPointF(100, 149));
    QVERIFY(fixture.press(vertex));
    fixture.release(vertex);
    QCOMPARE(fixture.modificationCount, 0);
    QCOMPARE(fixture.annotations.getSelectedAnnotations().size(), size_t(2));
    QCOMPARE(fixture.numbers(polygon, "Vertices").size(), size_t(6));
}

void AnnotationSelectionTest::lockedAnnotationIsNotTransformed()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(50, 50, 60, 40), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    PDFObjectFactory factory;
    factory.beginDictionary();
    factory.beginDictionaryItem("F");
    factory << PDFInteger(PDFAnnotation::Locked);
    factory.endDictionaryItem();
    factory.endDictionary();
    builder.mergeTo(square, factory.takeObject());
    SelectionFixture fixture(builder.build());

    // Locked annotation can be selected (and copied), but not moved or deleted
    QVERIFY(fixture.click(fixture.device(QPointF(80, 70))));
    QVERIFY(fixture.annotations.isAnnotationSelected(square));
    const PDFAnnotationManager::PageAnnotations& pageAnnotations = fixture.annotations.getPageAnnotations(0);
    QCOMPARE(pageAnnotations.annotations.size(), size_t(1));
    QVERIFY(fixture.annotations.isAnnotationSelectable(pageAnnotations.annotations.front()));
    QVERIFY(!fixture.annotations.canTransformAnnotation(pageAnnotations.annotations.front()));
    QVERIFY(!fixture.annotations.canDeleteAnnotation(pageAnnotations.annotations.front()));

    fixture.annotations.rotateSelectedAnnotations(90.0);
    QVERIFY(!fixture.key(Qt::Key_Right));
    QVERIFY(fixture.key(Qt::Key_Delete));
    QCOMPARE(fixture.modificationCount, 0);
    QCOMPARE(fixture.pageAnnotations().size(), size_t(1));

    // There is no selection frame, so a press at the corner of the annotation
    // selects it instead of starting the resize
    const QPoint corner = fixture.pageToDevice().mapRect(fixture.rectangle(square)).bottomRight().toPoint() - QPoint(2, 2);
    QVERIFY(fixture.press(corner));
    QVERIFY(fixture.annotations.isAnnotationSelected(square));
    fixture.move(corner + QPoint(30, 30));
    fixture.release(corner + QPoint(30, 30));
    QCOMPARE(fixture.modificationCount, 0);
}

void AnnotationSelectionTest::dropFromAnotherDocumentInsertsCopy()
{
    TwoSquares squares;
    SelectionFixture fixture(squares.document);

    // Another document with a stamp
    PDFDocumentBuilder otherBuilder;
    const PDFObjectReference otherPage = otherBuilder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference stamp = otherBuilder.createAnnotationStamp(otherPage, QRectF(20, 20, 120, 40), Stamp::Approved, "Title", "Subject", "Contents");
    const PDFDocument other = otherBuilder.build();

    QMimeData mimeData;
    QVERIFY(!fixture.annotations.canAcceptAnnotationDrag(&mimeData));
    mimeData.setData(PDFAnnotationManipulator::getMimeType(), PDFAnnotationManipulator::serializeAnnotations(&other, { stamp }));
    QVERIFY(fixture.annotations.canAcceptAnnotationDrag(&mimeData));

    const QPoint dropPosition = fixture.device(QPointF(200, 250));
    QVERIFY(fixture.annotations.handleAnnotationDrop(&mimeData, dropPosition, Qt::MoveAction));
    QCOMPARE(fixture.modificationCount, 1);
    QCOMPARE(fixture.pageAnnotations().size(), size_t(3));

    const std::vector<PDFObjectReference> selection = fixture.annotations.getSelectedAnnotations();
    QCOMPARE(selection.size(), size_t(1));

    PDFDocumentDataLoaderDecorator otherLoader(&other);
    const QRectF stampRectangle = otherLoader.readRectangle(other.getDictionaryFromObject(other.getObjectByReference(stamp))->get("Rect"), QRectF()).normalized();
    QRectF expected = stampRectangle;
    expected.moveCenter(QPointF(200, 250));
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(selection.front()), expected));

    // Drop outside of the pages is refused
    QVERIFY(!fixture.annotations.handleAnnotationDrop(&mimeData, QPoint(-100, -100), Qt::CopyAction));
    QCOMPARE(fixture.modificationCount, 1);
}

void AnnotationSelectionTest::selectionSurvivesDocumentModification()
{
    TwoSquares squares;
    SelectionFixture fixture(squares.document);
    fixture.annotations.setSelectedAnnotations({ squares.first, squares.second });

    // Modification of the annotations keeps the selection
    fixture.annotations.translateSelectedAnnotations(QPointF(5.0, 5.0));
    QCOMPARE(fixture.modificationCount, 1);
    QCOMPARE(fixture.annotations.getSelectedAnnotations().size(), size_t(2));
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(squares.second), QRectF(155, 155, 40, 40)));

    // Annotation removed by somebody else disappears from the selection
    QSignalSpy selectionChanges(&fixture.annotations, &PDFWidgetAnnotationManager::selectionChanged);
    PDFDocumentModifier modifier(fixture.document.data());
    modifier.markAnnotationsChanged();
    modifier.getBuilder()->removeAnnotation(squares.page, squares.second);
    QVERIFY(modifier.finalize());
    fixture.document = modifier.getDocument();
    fixture.apply(PDFModifiedDocument(fixture.document, nullptr, modifier.getFlags()));
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ squares.first });
    QCOMPARE(selectionChanges.count(), 1);

    // New document resets the selection
    fixture.apply(PDFModifiedDocument(fixture.document, nullptr));
    QVERIFY(!fixture.annotations.hasSelection());
}

void AnnotationSelectionTest::selectionApiIgnoresUnselectableAnnotations()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference note = builder.createAnnotationText(page, QRectF(50, 50, 20, 20), TextAnnotationIcon::Note, "Title", "Subject", "Contents", true);
    const PDFObjectReference link = builder.createAnnotationLink(page, QRectF(100, 100, 50, 20), QString("https://example.com"), LinkHighlightMode::Invert);
    SelectionFixture fixture(builder.build());

    PDFDocumentDataLoaderDecorator loader(fixture.document.data());
    const PDFObjectReference popup = loader.readReferenceFromDictionary(fixture.document->getDictionaryFromObject(fixture.document->getObjectByReference(note)), "Popup");
    QVERIFY(popup.isValid());

    // Links, popups and invalid references cannot be selected, duplicates are ignored
    fixture.annotations.setSelectedAnnotations({ link, popup, PDFObjectReference(), note, note });
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ note });

    fixture.annotations.selectAnnotation(link, false);
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ note });

    fixture.annotations.deselectAnnotation(note);
    QVERIFY(!fixture.annotations.hasSelection());

    // Select all selects only the note
    fixture.annotations.selectAllAnnotations();
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ note });
}

void AnnotationSelectionTest::pointEditWithoutPageEntry()
{
    // The entry P of an annotation is optional. The appearance must follow
    // the geometry also for the annotations, which do not have it.
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference polygon = builder.createAnnotationPolygon(page, { QPointF(50, 50), QPointF(150, 50), QPointF(100, 150) }, 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture::setEntry(builder, polygon, "P", PDFObject());
    SelectionFixture fixture(builder.build());

    const PDFObject oldAppearance = fixture.entry(polygon, "AP");
    QVERIFY(fixture.annotations.moveAnnotationPoint(polygon, 2, QPointF(180, 150)));
    QVERIFY(fixture.entry(polygon, "AP") != oldAppearance);

    const PDFObject movedAppearance = fixture.entry(polygon, "AP");
    fixture.annotations.setSelectedAnnotations({ polygon });
    fixture.annotations.rotateSelectedAnnotations(90.0);
    QVERIFY(fixture.entry(polygon, "AP") != movedAppearance);
}

void AnnotationSelectionTest::selectingAnnotationOverLinkDoesNotActivateLink()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    builder.createAnnotationLink(page, QRectF(50, 50, 60, 40), "https://example.com", LinkHighlightMode::Invert);
    builder.createAnnotationLink(page, QRectF(150, 150, 60, 40), "https://example.org", LinkHighlightMode::Invert);
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(50, 50, 60, 40), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture fixture(builder.build());

    int actionCount = 0;
    QObject::connect(&fixture.annotations, &PDFWidgetAnnotationManager::actionTriggered, [&actionCount]() { ++actionCount; });

    // The click selects the annotation, which lies over the link, it must not navigate
    fixture.move(fixture.device(QPointF(80, 70)), Qt::NoModifier, Qt::NoButton);
    QVERIFY(fixture.click(fixture.device(QPointF(80, 70))));
    QVERIFY(fixture.annotations.isAnnotationSelected(square));
    QCOMPARE(actionCount, 0);

    // The same for a click with a modifier
    QVERIFY(fixture.click(fixture.device(QPointF(80, 70)), Qt::ControlModifier));
    QVERIFY(!fixture.annotations.isAnnotationSelected(square));
    QCOMPARE(actionCount, 0);

    // The link itself is activated by a click
    fixture.move(fixture.device(QPointF(180, 170)), Qt::NoModifier, Qt::NoButton);
    QVERIFY(fixture.click(fixture.device(QPointF(180, 170))));
    QCOMPARE(actionCount, 1);

    // The button pressed over the link and released elsewhere does nothing,
    // and neither does the button pressed elsewhere and released over the link
    QVERIFY(fixture.press(fixture.device(QPointF(180, 170))));
    fixture.move(fixture.device(QPointF(250, 20)));
    fixture.release(fixture.device(QPointF(250, 20)));
    QCOMPARE(actionCount, 1);

    fixture.press(fixture.device(QPointF(250, 20)));
    fixture.move(fixture.device(QPointF(180, 170)));
    fixture.release(fixture.device(QPointF(180, 170)));
    QCOMPARE(actionCount, 1);
}

void AnnotationSelectionTest::hiddenAnnotationAndReplyHaveMenu()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference hidden = builder.createAnnotationSquare(page, QRectF(50, 50, 60, 40), 1.0, Qt::yellow, Qt::black, "Hidden", "Subject", "Contents");
    const PDFObjectReference note = builder.createAnnotationText(page, QRectF(150, 150, 20, 20), TextAnnotationIcon::Note, "Title", "Subject", "Contents", false);
    const PDFObjectReference reply = builder.createAnnotationText(page, QRectF(150, 150, 20, 20), TextAnnotationIcon::Note, "Title", "Subject", "Reply", false);
    const PDFObjectReference lockedReply = builder.createAnnotationText(page, QRectF(150, 150, 20, 20), TextAnnotationIcon::Note, "Title", "Subject", "Locked", false);
    SelectionFixture::setEntry(builder, hidden, "F", PDFObject::createInteger(PDFAnnotation::Hidden));
    SelectionFixture::setEntry(builder, reply, "IRT", PDFObject::createReference(note));
    SelectionFixture::setEntry(builder, lockedReply, "IRT", PDFObject::createReference(note));
    SelectionFixture::setEntry(builder, lockedReply, "F", PDFObject::createInteger(PDFAnnotation::Locked));
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ note });

    // The sidebar lists hidden annotations and replies. They cannot be selected on the page,
    // but the user must be able to manage them - for example to make the annotation visible again.
    std::map<QString, bool> actions = SelectionFixture::menuActions([&]() { fixture.annotations.showAnnotationMenu(hidden, page, QPoint(100, 100)); });
    QVERIFY(actions.count("Edit...") && actions["Edit..."]);
    QVERIFY(actions.count("Delete") && actions["Delete"]);
    QVERIFY(!actions.count("Rotate 90° Clockwise"));
    QVERIFY(!fixture.annotations.hasSelection());

    actions = SelectionFixture::menuActions([&]() { fixture.annotations.showAnnotationMenu(reply, page, QPoint(100, 100)); });
    QVERIFY(actions.count("Edit...") && actions["Edit..."]);
    QVERIFY(actions.count("Delete") && actions["Delete"]);
    QVERIFY(!actions.count("Show Popup Window"));

    actions = SelectionFixture::menuActions([&]() { fixture.annotations.showAnnotationMenu(lockedReply, page, QPoint(100, 100)); });
    QVERIFY(actions.count("Delete") && !actions["Delete"]);

    // Annotation, which can be selected, gets the menu of the selection
    actions = SelectionFixture::menuActions([&]() { fixture.annotations.showAnnotationMenu(note, page, QPoint(100, 100)); });
    QVERIFY(actions.count("Copy") && actions["Copy"]);
    QVERIFY(fixture.annotations.isAnnotationSelected(note));

    // Invalid annotation or page
    QVERIFY(SelectionFixture::menuActions([&]() { fixture.annotations.showAnnotationMenu(PDFObjectReference(), page, QPoint(100, 100)); }).empty());
    QVERIFY(SelectionFixture::menuActions([&]() { fixture.annotations.showAnnotationMenu(note, PDFObjectReference(), QPoint(100, 100)); }).empty());
}

void AnnotationSelectionTest::flipKeepsSideOfLeaderLines()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference line = builder.createAnnotationLine(page, QRectF(0, 0, 300, 300), QPointF(50, 150), QPointF(150, 150), 1.0, Qt::red, Qt::blue,
                                                                 "Title", "Subject", "", AnnotationLineEnding::None, AnnotationLineEnding::None, 20.0, 0.0, 0.0, false, false);
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ line });

    // Mirroring of the left and the right side must not move the leader lines vertically
    const QRectF original = fixture.rectangle(line);
    fixture.annotations.flipSelectedAnnotations(Qt::Horizontal);
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(line), original, 0.01));

    // Mirroring of the top and the bottom moves them below the line
    fixture.annotations.flipSelectedAnnotations(Qt::Vertical);
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(line), original, 0.01));
    QVERIFY(fixture.numbers(line, "L")[1] > 165.0);
}

void AnnotationSelectionTest::handleHasPrecedenceOverModifiers()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference line = builder.createAnnotationLine(page, QRectF(0, 0, 300, 300), QPointF(100, 150), QPointF(200, 150), 1.0, Qt::red, Qt::blue,
                                                                 "Title", "Subject", "Contents", AnnotationLineEnding::None, AnnotationLineEnding::None);
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(50, 30, 60, 40), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture fixture(builder.build());

    // Shift is held before the point is pressed - the point is dragged with the
    // constrained direction, the annotation is not removed from the selection
    fixture.annotations.setSelectedAnnotations({ line });
    QVERIFY(fixture.press(fixture.device(QPointF(200, 150)), Qt::ShiftModifier));
    QVERIFY(fixture.move(fixture.device(QPointF(180, 226)), Qt::ShiftModifier));
    QVERIFY(fixture.release(fixture.device(QPointF(180, 226)), Qt::ShiftModifier));
    QCOMPARE(fixture.modificationCount, 1);
    QVERIFY(fixture.annotations.isAnnotationSelected(line));

    const std::vector<PDFReal> points = fixture.numbers(line, "L");
    QCOMPARE(points.size(), size_t(4));
    QVERIFY(std::abs((points[2] - points[0]) - (points[3] - points[1])) < 0.01);
    QVERIFY(points[2] - points[0] > 70.0);

    // Shift is held before the corner of the frame is pressed - the aspect ratio is kept
    fixture.annotations.setSelectedAnnotations({ square });
    const QRectF frame = fixture.pageToDevice().mapRect(fixture.rectangle(square)).normalized();
    QVERIFY(fixture.press(frame.bottomRight().toPoint(), Qt::ShiftModifier));
    QVERIFY(fixture.move(frame.bottomRight().toPoint() + QPoint(60, 5), Qt::ShiftModifier));
    QVERIFY(fixture.release(frame.bottomRight().toPoint() + QPoint(60, 5), Qt::ShiftModifier));
    QCOMPARE(fixture.modificationCount, 2);
    QVERIFY(fixture.annotations.isAnnotationSelected(square));

    const QRectF resized = fixture.rectangle(square);
    QVERIFY(resized.width() > 70.0);
    QVERIFY(std::abs(resized.width() / resized.height() - 1.5) < 0.02);
}

void AnnotationSelectionTest::controlPressKeepsSelectionForDragging()
{
    TwoSquares squares;
    SelectionFixture fixture(squares.document);
    fixture.annotations.setSelectedAnnotations({ squares.first });

    // Ctrl + drag copies the selection, so the pressed annotation must stay
    // selected. It is removed from the selection, if it is not dragged.
    QVERIFY(fixture.press(fixture.device(QPointF(80, 70)), Qt::ControlModifier));
    QVERIFY(fixture.annotations.isAnnotationSelected(squares.first));
    QVERIFY(fixture.release(fixture.device(QPointF(80, 70)), Qt::ControlModifier));
    QVERIFY(!fixture.annotations.isAnnotationSelected(squares.first));

    // Annotation, which is not selected, is added to the selection at once
    fixture.annotations.setSelectedAnnotations({ squares.first });
    QVERIFY(fixture.press(fixture.device(QPointF(170, 170)), Qt::ShiftModifier));
    QVERIFY(fixture.annotations.isAnnotationSelected(squares.second));
    fixture.release(fixture.device(QPointF(170, 170)), Qt::ShiftModifier);
    QVERIFY(fixture.annotations.getSelectedAnnotations() == (std::vector<PDFObjectReference>{ squares.first, squares.second }));
    QCOMPARE(fixture.modificationCount, 0);
}

void AnnotationSelectionTest::flipAndNudgeAfterViewRotation()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference line = builder.createAnnotationLine(page, QRectF(0, 0, 300, 300), QPointF(100, 150), QPointF(200, 150), 1.0, Qt::red, Qt::blue,
                                                                 "Title", "Subject", "Contents", AnnotationLineEnding::OpenArrow, AnnotationLineEnding::None);
    SelectionFixture fixture(builder.build());

    // The view is rotated by the user, so the line is vertical on the screen
    fixture.widget.getDrawWidgetProxy()->performOperation(PDFDrawWidgetProxy::RotateRight);
    fixture.annotations.setSelectedAnnotations({ line });

    // Returns the end of the line with the arrow and the end without it (device coordinates).
    // Mirroring can swap the end points of the line together with the line endings.
    auto getDevicePoints = [&fixture, line]()
    {
        PDFDocumentDataLoaderDecorator loader(fixture.document.data());
        const std::vector<QByteArray> lineEndings = loader.readNameArrayFromDictionary(fixture.document->getDictionaryFromObject(fixture.document->getObjectByReference(line)), "LE");
        const std::vector<PDFReal> points = fixture.numbers(line, "L");
        const QPointF start = fixture.pageToDevice().map(QPointF(points[0], points[1]));
        const QPointF end = fixture.pageToDevice().map(QPointF(points[2], points[3]));
        return (lineEndings.front() == "OpenArrow") ? std::make_pair(start, end) : std::make_pair(end, start);
    };

    const auto original = getDevicePoints();
    QVERIFY(std::abs(original.first.x() - original.second.x()) < 0.5);

    // Mirroring of the left and the right side does not change a vertical line
    fixture.annotations.flipSelectedAnnotations(Qt::Horizontal);
    auto current = getDevicePoints();
    QVERIFY(QLineF(original.first, current.first).length() < 0.5);
    QVERIFY(QLineF(original.second, current.second).length() < 0.5);

    // Mirroring of the top and the bottom swaps its end points
    fixture.annotations.flipSelectedAnnotations(Qt::Vertical);
    current = getDevicePoints();
    QVERIFY(QLineF(original.first, current.second).length() < 0.5);
    QVERIFY(QLineF(original.second, current.first).length() < 0.5);

    // Arrows move the annotation in the direction given on the screen
    const QPointF beforeNudge = getDevicePoints().first;
    QVERIFY(fixture.key(Qt::Key_Right, Qt::ShiftModifier));
    const QPointF afterNudge = getDevicePoints().first;
    QVERIFY(afterNudge.x() > beforeNudge.x() + 1.0);
    QVERIFY(std::abs(afterNudge.y() - beforeNudge.y()) < 0.5);
}

void AnnotationSelectionTest::cutPreservesReplies()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference parent = builder.createAnnotationSquare(page, QRectF(50, 50, 60, 40), 1.0, Qt::yellow, Qt::black, "Parent", "Subject", "Parent text");
    const PDFObjectReference reply = builder.createAnnotationSquare(page, QRectF(50, 50, 60, 40), 1.0, Qt::yellow, Qt::black, "Reply", "Subject", "Important reply");
    const PDFObjectReference nestedReply = builder.createAnnotationSquare(page, QRectF(50, 50, 60, 40), 1.0, Qt::yellow, Qt::black, "Reply", "Subject", "Reply to the reply");
    SelectionFixture::setEntry(builder, reply, "IRT", PDFObject::createReference(parent));
    SelectionFixture::setEntry(builder, nestedReply, "IRT", PDFObject::createReference(reply));
    SelectionFixture fixture(builder.build());

    fixture.annotations.setSelectedAnnotations({ parent });
    fixture.annotations.cutSelectedAnnotations();
    QVERIFY(fixture.pageAnnotations().empty());
    QCOMPARE(fixture.modificationCount, 1);

    // The whole discussion is pasted, the replies are linked to the pasted annotations
    fixture.annotations.pasteAnnotations(std::nullopt);
    QCOMPARE(fixture.modificationCount, 2);
    const std::vector<PDFObjectReference> pasted = fixture.pageAnnotations();
    QCOMPARE(pasted.size(), size_t(3));
    QCOMPARE(fixture.contents(pasted[0]), QString("Parent text"));
    QCOMPARE(fixture.contents(pasted[1]), QString("Important reply"));
    QCOMPARE(fixture.contents(pasted[2]), QString("Reply to the reply"));
    QCOMPARE(fixture.entry(pasted[1], "IRT").getReference(), pasted[0]);
    QCOMPARE(fixture.entry(pasted[2], "IRT").getReference(), pasted[1]);

    // Only the annotation is selected, the replies are not selectable
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ pasted[0] });
}

void AnnotationSelectionTest::cutSkipsLockedAnnotations()
{
    TwoSquares squares;
    PDFDocumentBuilder builder(&squares.document);
    SelectionFixture::setEntry(builder, squares.second, "F", PDFObject::createInteger(PDFAnnotation::Locked));
    SelectionFixture fixture(builder.build());

    // Locked annotation cannot be deleted, so it must not get into the clipboard -
    // otherwise pasting would create its copy
    fixture.annotations.setSelectedAnnotations({ squares.first, squares.second });
    fixture.annotations.cutSelectedAnnotations();
    QVERIFY(fixture.pageAnnotations() == std::vector<PDFObjectReference>{ squares.second });

    fixture.annotations.pasteAnnotations(std::nullopt);
    QCOMPARE(fixture.pageAnnotations().size(), size_t(2));
    QCOMPARE(fixture.contents(fixture.pageAnnotations().back()), QString("First contents"));

    // Nothing can be deleted, so the clipboard is not touched
    QApplication::clipboard()->clear();
    fixture.annotations.setSelectedAnnotations({ squares.second });
    fixture.annotations.cutSelectedAnnotations();
    QVERIFY(!fixture.annotations.canPasteAnnotations());
    QCOMPARE(fixture.pageAnnotations().size(), size_t(2));
}

void AnnotationSelectionTest::measurementFollowsGeometry()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference line = builder.createAnnotationLine(page, QRectF(0, 0, 300, 300), QPointF(50, 150), QPointF(150, 150), 1.0, Qt::red, Qt::blue,
                                                                 "Title", "Subject", "100 pt", AnnotationLineEnding::None, AnnotationLineEnding::None, 0.0, 0.0, 0.0, true, true);
    SelectionFixture::setEntry(builder, line, "IT", PDFObject::createName("LineDimension"));
    SelectionFixture fixture(builder.build());

    // The end point of the dimension line is dragged, the displayed value must follow
    fixture.annotations.setSelectedAnnotations({ line });
    QVERIFY(fixture.press(fixture.device(QPointF(150, 150))));
    QVERIFY(fixture.move(fixture.device(QPointF(250, 150))));
    QVERIFY(fixture.release(fixture.device(QPointF(250, 150))));

    const std::vector<PDFReal> points = fixture.numbers(line, "L");
    const PDFReal length = std::hypot(points[2] - points[0], points[3] - points[1]);
    QVERIFY(std::abs(length - 200.0) < 1.0);
    QCOMPARE(fixture.contents(line), QString("%1 pt").arg(qRound(length)));
}

void AnnotationSelectionTest::pointContextMenuHasPrecedence()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference polygon = builder.createAnnotationPolygon(page, { QPointF(50, 50), QPointF(150, 50), QPointF(150, 150), QPointF(50, 150) }, 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(130, 130, 60, 60), 1.0, Qt::green, Qt::black, "Overlap", "Subject", "Overlap");
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ polygon });

    // The vertex of the selected polygon is covered by another annotation. The right
    // click must offer the operations of the vertex and keep the selection.
    std::map<QString, bool> actions = SelectionFixture::menuActions([&]() { fixture.press(fixture.device(QPointF(150, 150)), Qt::NoModifier, Qt::RightButton); });
    QVERIFY(actions.count("Delete Point"));
    QVERIFY(fixture.annotations.isAnnotationSelected(polygon));

    // The same for a segment of the polygon
    actions = SelectionFixture::menuActions([&]() { fixture.press(fixture.device(QPointF(150, 140)), Qt::NoModifier, Qt::RightButton); });
    QVERIFY(actions.count("Insert Point"));
    QVERIFY(fixture.annotations.isAnnotationSelected(polygon));

    // Elsewhere, the right click selects the annotation under the cursor
    actions = SelectionFixture::menuActions([&]() { fixture.press(fixture.device(QPointF(180, 180)), Qt::NoModifier, Qt::RightButton); });
    QVERIFY(!actions.count("Insert Point"));
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ square });
}

void AnnotationSelectionTest::handlesFollowCapabilities()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference note = builder.createAnnotationText(page, QRectF(50, 200, 20, 20), TextAnnotationIcon::Note, "Title", "Subject", "Contents", false);
    const PDFObjectReference freeText = builder.createAnnotationFreeText(page, QRectF(150, 200, 100, 50), "Title", "Subject", "Contents", Qt::AlignLeft);
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(50, 50, 60, 40), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture fixture(builder.build());

    auto getMenuActions = [&fixture](PDFObjectReference annotation)
    {
        return SelectionFixture::menuActions([&]() { fixture.annotations.showAnnotationMenu(annotation, fixture.document->getCatalog()->getPage(0)->getPageReference(), QPoint(100, 100)); });
    };

    // A sticky note can only be moved
    std::map<QString, bool> actions = getMenuActions(note);
    QVERIFY(actions.count("Rotate 90° Clockwise") && !actions["Rotate 90° Clockwise"]);
    QVERIFY(actions.count("Flip Horizontal") && !actions["Flip Horizontal"]);
    QVERIFY(actions.count("This annotation can only be moved, its size is fixed."));

    // A text box can be resized, but it cannot be rotated (the text would not rotate)
    actions = getMenuActions(freeText);
    QVERIFY(!actions["Rotate 90° Clockwise"]);
    QVERIFY(!actions["Flip Horizontal"]);
    QVERIFY(actions.count("This annotation can be moved and resized, it cannot be rotated."));

    // A square can be rotated by the right angle, mirroring does not change it
    actions = getMenuActions(square);
    QVERIFY(actions["Rotate 90° Clockwise"]);
    QVERIFY(!actions["Flip Horizontal"]);
    QVERIFY(actions.count("This annotation can be rotated only in steps of 90°."));

    // The layout of a group can be always transformed
    fixture.annotations.setSelectedAnnotations({ note, freeText });
    actions = SelectionFixture::menuActions([&]() { fixture.press(fixture.device(QPointF(160, 210)), Qt::NoModifier, Qt::RightButton); });
    QVERIFY(actions["Rotate 90° Clockwise"]);
    QVERIFY(actions["Flip Horizontal"]);
    QVERIFY(actions.count("Selected annotations: 2, pages: 1"));

    // The text box has no rotation handle - a press at its position hits an empty
    // area, so the selection is cleared (and a rubber band starts)
    fixture.annotations.setSelectedAnnotations({ freeText });
    const QRectF textFrame = fixture.pageToDevice().mapRect(fixture.rectangle(freeText)).normalized();
    const QPoint rotationHandle = QPointF(textFrame.center().x(), textFrame.top() - PDFWidgetUtils::scaleDPI_x(&fixture.widget, 24)).toPoint();
    QVERIFY(fixture.press(rotationHandle));
    fixture.release(rotationHandle);
    QVERIFY(!fixture.annotations.hasSelection());

    // It has the resize handles
    fixture.annotations.setSelectedAnnotations({ freeText });
    QVERIFY(fixture.press(textFrame.bottomRight().toPoint()));
    QVERIFY(fixture.move(textFrame.bottomRight().toPoint() + QPoint(20, 20)));
    QVERIFY(fixture.release(textFrame.bottomRight().toPoint() + QPoint(20, 20)));
    QCOMPARE(fixture.modificationCount, 1);
    QVERIFY(fixture.rectangle(freeText).width() > 105.0);

    // The note has no handles at all - the rotation handle is missing (the press hits an
    // empty area: the selection is cleared, a rubber band starts)...
    fixture.annotations.setSelectedAnnotations({ note });
    const QRectF noteFrame = fixture.displayedRectangle(note);
    const QPoint noteRotationHandle = QPointF(noteFrame.center().x(), noteFrame.top() - PDFWidgetUtils::scaleDPI_x(&fixture.widget, 24)).toPoint();
    QVERIFY(fixture.press(noteRotationHandle));
    fixture.release(noteRotationHandle);
    QVERIFY(!fixture.annotations.hasSelection());

    // ...and a press just outside of its corner (where the resize handle would be) too
    fixture.annotations.setSelectedAnnotations({ note });
    const QPoint noteCorner = noteFrame.bottomRight().toPoint() + QPoint(3, 3);
    QVERIFY(fixture.press(noteCorner));
    fixture.release(noteCorner);
    QVERIFY(!fixture.annotations.hasSelection());
    QCOMPARE(fixture.modificationCount, 1);
}

void AnnotationSelectionTest::rotationHandleOfSquareSnapsToRightAngle()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(100, 100, 80, 40), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ square });

    const QRectF frame = fixture.pageToDevice().mapRect(fixture.rectangle(square)).normalized();
    const QPointF center = frame.center();
    const QPointF handle(center.x(), frame.top() - PDFWidgetUtils::scaleDPI_x(&fixture.widget, 24));
    const qreal radius = center.y() - handle.y();

    auto rotatedHandle = [&](qreal degrees)
    {
        const qreal radians = qDegreesToRadians(degrees);
        return QPointF(center.x() + radius * std::sin(radians), center.y() - radius * std::cos(radians)).toPoint();
    };

    // The shape of a square cannot be rotated by an arbitrary angle, so the handle
    // snaps to the right angles - the preview shows exactly, what is going to happen
    QVERIFY(fixture.press(handle.toPoint()));
    QVERIFY(fixture.move(rotatedHandle(30.0)));
    QVERIFY(fixture.release(rotatedHandle(30.0)));
    QCOMPARE(fixture.modificationCount, 0);

    QVERIFY(fixture.press(handle.toPoint()));
    QVERIFY(fixture.move(rotatedHandle(80.0)));
    QVERIFY(fixture.release(rotatedHandle(80.0)));
    QCOMPARE(fixture.modificationCount, 1);
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(square), QRectF(120, 80, 40, 80)));
}

void AnnotationSelectionTest::frameOfNoRotateAnnotation()
{
    // The page is rotated, but the annotation is not rotated with it (flag NoRotate),
    // so it is not displayed by the matrix of the page
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(60, 100, 80, 40), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture::setEntry(builder, page, "Rotate", PDFObject::createInteger(90));
    SelectionFixture::setEntry(builder, square, "F", PDFObject::createInteger(PDFAnnotation::NoRotate));
    SelectionFixture fixture(builder.build());

    const QRectF displayed = fixture.displayedRectangle(square);
    const QRectF rotated = fixture.pageToDevice().mapRect(fixture.rectangle(square)).normalized();
    QVERIFY(!SelectionFixture::fuzzyCompare(displayed, rotated, 2.0));

    // The annotation is selected, where it is displayed
    QPoint insideDisplayed;
    for (const QPointF& candidate : { QPointF(displayed.right() - 3.0, displayed.center().y()), QPointF(displayed.left() + 3.0, displayed.center().y()),
                                      QPointF(displayed.center().x(), displayed.top() + 3.0), QPointF(displayed.center().x(), displayed.bottom() - 3.0) })
    {
        if (!rotated.contains(candidate))
        {
            insideDisplayed = candidate.toPoint();
            break;
        }
    }
    QVERIFY(!insideDisplayed.isNull());
    QVERIFY(fixture.click(insideDisplayed));
    QVERIFY(fixture.annotations.isAnnotationSelected(square));

    // The handles are at the corners of the displayed annotation and they
    // resize it exactly the way, the user sees it
    QVERIFY(fixture.press(displayed.bottomRight().toPoint()));
    QVERIFY(fixture.move(displayed.bottomRight().toPoint() + QPoint(30, 20)));
    QVERIFY(fixture.release(displayed.bottomRight().toPoint() + QPoint(30, 20)));
    QCOMPARE(fixture.modificationCount, 1);

    QRectF expected = displayed;
    expected.setBottomRight(displayed.bottomRight() + QPointF(30, 20));
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.displayedRectangle(square), expected, 2.0));

    // The corner, to which the displayed annotation is anchored, is moved
    const QRectF resized = fixture.displayedRectangle(square);
    QVERIFY(fixture.press(resized.topLeft().toPoint()));
    QVERIFY(fixture.move(resized.topLeft().toPoint() - QPoint(20, 10)));
    QVERIFY(fixture.release(resized.topLeft().toPoint() - QPoint(20, 10)));
    QCOMPARE(fixture.modificationCount, 2);

    expected = resized;
    expected.setTopLeft(resized.topLeft() - QPointF(20, 10));
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.displayedRectangle(square), expected, 2.0));
}

void AnnotationSelectionTest::nudgeOnDifferentlyRotatedPages()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page1 = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference page2 = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference first = builder.createAnnotationSquare(page1, QRectF(50, 50, 60, 40), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    const PDFObjectReference second = builder.createAnnotationSquare(page2, QRectF(50, 50, 60, 40), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture::setEntry(builder, page2, "Rotate", PDFObject::createInteger(90));
    SelectionFixture fixture(builder.build());

    fixture.annotations.setSelectedAnnotations({ first, second });
    QCOMPARE(fixture.annotations.getSelectedAnnotations().size(), size_t(2));

    // The right arrow moves both annotations to the right on the screen. The second page
    // is rotated, so it is another direction in its coordinate system (the top of the page
    // is on the right side of the screen, so the annotation moves up in the page coordinates).
    // Both pages are modified in a single step.
    QVERIFY(fixture.key(Qt::Key_Right, Qt::ShiftModifier));
    QCOMPARE(fixture.modificationCount, 1);
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(first), QRectF(60, 50, 60, 40), 0.01));
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(second), QRectF(50, 60, 60, 40), 0.01));
}

void AnnotationSelectionTest::thinShapeDoesNotBlockAnnotationsInside()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(120, 120, 40, 40), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    const PDFObjectReference polygon = builder.createAnnotationPolygon(page, { QPointF(50, 50), QPointF(250, 50), QPointF(250, 250), QPointF(50, 250) }, 1.0, QColor(), Qt::black, "Title", "Subject", "Contents");
    const PDFObjectReference line = builder.createAnnotationLine(page, QRectF(0, 0, 300, 300), QPointF(60, 60), QPointF(240, 240), 1.0, Qt::red, Qt::blue,
                                                                 "Title", "Subject", "", AnnotationLineEnding::None, AnnotationLineEnding::None);
    SelectionFixture fixture(builder.build());

    // The polygon is not filled and it is over the square, the diagonal line is over both.
    // A click inside the square selects the square, not the rectangle of the polygon (of the line).
    QVERIFY(fixture.click(fixture.device(QPointF(150, 130))));
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ square });

    // A click on the outline of the polygon selects the polygon, a click on the line selects the line
    QVERIFY(fixture.click(fixture.device(QPointF(250, 200))));
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ polygon });
    QVERIFY(fixture.click(fixture.device(QPointF(200, 200))));
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ line });

    // The rectangle of a thin shape still selects it, if nothing else is there
    fixture.annotations.clearSelection();
    QVERIFY(fixture.click(fixture.device(QPointF(80, 220))));
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ line });

    // The rectangle of the selected annotation is the target for moving it
    QVERIFY(fixture.click(fixture.device(QPointF(150, 130))));
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ line });
}

void AnnotationSelectionTest::altClickCyclesOverlappingAnnotations()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference bottom = builder.createAnnotationSquare(page, QRectF(50, 50, 100, 100), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    const PDFObjectReference middle = builder.createAnnotationSquare(page, QRectF(60, 60, 100, 100), 1.0, Qt::green, Qt::black, "Title", "Subject", "Contents");
    const PDFObjectReference top = builder.createAnnotationSquare(page, QRectF(70, 70, 100, 100), 1.0, Qt::red, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture fixture(builder.build());
    const QPoint position = fixture.device(QPointF(100, 100));

    QVERIFY(fixture.click(position));
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ top });

    // Alt + click selects the annotation below the selected one
    QVERIFY(fixture.click(position, Qt::AltModifier));
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ middle });
    QVERIFY(fixture.click(position, Qt::AltModifier));
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ bottom });
    QVERIFY(fixture.click(position, Qt::AltModifier));
    QVERIFY(fixture.annotations.getSelectedAnnotations() == std::vector<PDFObjectReference>{ top });

    // The same is offered by the context menu
    const std::map<QString, bool> actions = SelectionFixture::menuActions([&]() { fixture.press(position, Qt::NoModifier, Qt::RightButton); });
    QVERIFY(actions.count("Select Next Annotation at This Place"));
    QCOMPARE(fixture.modificationCount, 0);
}

void AnnotationSelectionTest::textBoxOfCalloutIsResizedAlone()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference callout = builder.createAnnotationFreeText(page, QRectF(10, 10, 190, 140), QRectF(110, 110, 80, 30), "Title", "Subject", "Contents",
                                                                        Qt::AlignLeft, QPointF(20, 20), QPointF(110, 120), AnnotationLineEnding::OpenArrow, AnnotationLineEnding::None);
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ callout });

    // The frame of the selection is the text box, not the rectangle of the annotation (which
    // covers also the callout line). So there is no handle at the corner of the rectangle...
    const QRectF annotationFrame = fixture.pageToDevice().mapRect(fixture.rectangle(callout)).normalized();
    const QRectF textFrame = fixture.pageToDevice().mapRect(QRectF(110, 110, 80, 30)).normalized();
    QVERIFY(fixture.press(annotationFrame.bottomLeft().toPoint() + QPoint(2, -2)));
    fixture.release(annotationFrame.bottomLeft().toPoint() + QPoint(2, -2));
    QCOMPARE(fixture.modificationCount, 0);

    // ...and the handle at the corner of the text box resizes just the text box. The
    // callout line still points to the same place.
    QVERIFY(fixture.press(textFrame.bottomRight().toPoint()));
    QVERIFY(fixture.move(textFrame.bottomRight().toPoint() + QPoint(40, 20)));
    QVERIFY(fixture.release(textFrame.bottomRight().toPoint() + QPoint(40, 20)));
    QCOMPARE(fixture.modificationCount, 1);

    const QRectF textRectangle = PDFAnnotationManipulator::getFreeTextRectangle(&fixture.document->getStorage(), callout);
    QVERIFY(textRectangle.width() > 90.0);
    QVERIFY(textRectangle.height() > 35.0);
    QVERIFY(std::abs(textRectangle.left() - 110.0) < 0.5);
    QVERIFY(std::abs(textRectangle.bottom() - 140.0) < 0.5);

    const std::vector<PDFReal> calloutLine = fixture.numbers(callout, "CL");
    QCOMPARE(calloutLine.size(), size_t(4));
    QVERIFY(std::abs(calloutLine[0] - 20.0) < 0.01 && std::abs(calloutLine[1] - 20.0) < 0.01);
    QVERIFY(std::abs(calloutLine[2] - textRectangle.left()) < 0.01);

    // The text box can be set also directly
    QVERIFY(fixture.annotations.setAnnotationTextRectangle(callout, QRectF(150, 200, 100, 40)));
    QVERIFY(SelectionFixture::fuzzyCompare(PDFAnnotationManipulator::getFreeTextRectangle(&fixture.document->getStorage(), callout), QRectF(150, 200, 100, 40), 0.01));
    QVERIFY(!fixture.annotations.setAnnotationTextRectangle(PDFObjectReference(), QRectF(150, 200, 100, 40)));
}

void AnnotationSelectionTest::calloutLineCanBeAddedAndRemoved()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference freeText = builder.createAnnotationFreeText(page, QRectF(150, 200, 100, 50), "Title", "Subject", "Contents", Qt::AlignLeft);
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ freeText });

    std::map<QString, bool> actions = SelectionFixture::menuActions([&]() { fixture.press(fixture.device(QPointF(200, 225)), Qt::NoModifier, Qt::RightButton); });
    // inkpage: the menu does not add a callout line to an inline text
    QVERIFY(!actions.count("Add Callout Line"));
    QVERIFY(!actions.count("Remove Callout Line"));

    // The callout line ends at the nearest edge of the text box
    QVERIFY(!fixture.annotations.addAnnotationCalloutLine(freeText, QPointF(200, 225)));
    QVERIFY(fixture.annotations.addAnnotationCalloutLine(freeText, QPointF(50, 100)));
    QVERIFY(SelectionFixture::fuzzyCompare(PDFAnnotationManipulator::getFreeTextRectangle(&fixture.document->getStorage(), freeText), QRectF(150, 200, 100, 50), 0.01));

    std::vector<PDFReal> calloutLine = fixture.numbers(freeText, "CL");
    QCOMPARE(calloutLine.size(), size_t(4));
    QCOMPARE(calloutLine[0], 50.0);
    QCOMPARE(calloutLine[1], 100.0);
    QVERIFY((calloutLine[2] == 150.0 && calloutLine[3] == 225.0) || (calloutLine[2] == 200.0 && calloutLine[3] == 200.0));

    actions = SelectionFixture::menuActions([&]() { fixture.press(fixture.device(QPointF(200, 225)), Qt::NoModifier, Qt::RightButton); });
    QVERIFY(actions.count("Remove Callout Line"));

    // The knee of the callout line is a point, which can be inserted and removed
    QVERIFY(fixture.annotations.insertAnnotationPoint(freeText, 0, QPointF(100, 225)));
    QCOMPARE(fixture.numbers(freeText, "CL").size(), size_t(6));
    QVERIFY(!fixture.annotations.insertAnnotationPoint(freeText, 0, QPointF(80, 200)));
    QVERIFY(!fixture.annotations.removeAnnotationPoint(freeText, 0));
    QVERIFY(fixture.annotations.removeAnnotationPoint(freeText, 1));
    QCOMPARE(fixture.numbers(freeText, "CL").size(), size_t(4));

    QVERIFY(fixture.annotations.removeAnnotationCalloutLine(freeText));
    QVERIFY(fixture.numbers(freeText, "CL").empty());
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(freeText), QRectF(150, 200, 100, 50), 0.01));
    QVERIFY(!fixture.annotations.removeAnnotationCalloutLine(PDFObjectReference()));
    QVERIFY(!fixture.annotations.addAnnotationCalloutLine(PDFObjectReference(), QPointF(50, 100)));
}

void AnnotationSelectionTest::markedLineEndsAndParts()
{
    const QPolygonF lines = { QPointF(50, 212), QPointF(250, 212), QPointF(50, 200), QPointF(250, 200),
                              QPointF(50, 192), QPointF(150, 192), QPointF(50, 180), QPointF(150, 180) };

    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference highlight = builder.createAnnotationHighlight(page, lines, Qt::yellow);
    SelectionFixture fixture(builder.build());

    QVERIFY(fixture.click(fixture.device(QPointF(100, 206))));
    QVERIFY(fixture.annotations.isAnnotationSelected(highlight));

    // The end of the second marked line is dragged, so the line is longer. It keeps its height.
    QVERIFY(fixture.press(fixture.device(QPointF(150, 186))));
    QVERIFY(fixture.move(fixture.device(QPointF(200, 170))));
    QVERIFY(fixture.release(fixture.device(QPointF(200, 170))));
    QCOMPARE(fixture.modificationCount, 1);

    std::vector<PDFReal> quadPoints = fixture.numbers(highlight, "QuadPoints");
    QCOMPARE(quadPoints.size(), size_t(16));
    QVERIFY(std::abs(quadPoints[10] - 200.0) < 1.0);
    QCOMPARE(quadPoints[11], 192.0);
    QVERIFY(std::abs(quadPoints[14] - 200.0) < 1.0);
    QCOMPARE(quadPoints[15], 180.0);
    QCOMPARE(quadPoints[2], 250.0);

    // A single marked line can be deleted
    const std::map<QString, bool> actions = SelectionFixture::menuActions([&]() { fixture.press(fixture.device(QPointF(100, 206)), Qt::NoModifier, Qt::RightButton); });
    QVERIFY(actions.count("Delete This Marked Area"));

    QVERIFY(fixture.annotations.removeAnnotationPart(highlight, 0));
    quadPoints = fixture.numbers(highlight, "QuadPoints");
    QCOMPARE(quadPoints.size(), size_t(8));
    QCOMPARE(quadPoints[1], 192.0);
    QVERIFY(!fixture.annotations.removeAnnotationPart(highlight, 0));
    QVERIFY(!fixture.annotations.removeAnnotationPart(PDFObjectReference(), 0));
}

void AnnotationSelectionTest::pointSnapsToOtherAnnotation()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference polygon = builder.createAnnotationPolygon(page, { QPointF(50, 50), QPointF(150, 50), QPointF(100, 150) }, 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(200, 200, 40, 40), 1.0, Qt::green, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture fixture(builder.build());
    const QPointF corner = fixture.rectangle(square).topLeft();

    // The vertex is dropped near the corner of the square, so it snaps to the corner
    fixture.annotations.setSelectedAnnotations({ polygon });
    QVERIFY(fixture.press(fixture.device(QPointF(100, 150))));
    QVERIFY(fixture.move(fixture.device(corner + QPointF(1.0, -1.0))));
    QVERIFY(fixture.release(fixture.device(corner + QPointF(1.0, -1.0))));

    std::vector<PDFReal> vertices = fixture.numbers(polygon, "Vertices");
    QVERIFY(std::abs(vertices[4] - corner.x()) < 0.01);
    QVERIFY(std::abs(vertices[5] - corner.y()) < 0.01);

    // Ctrl disables the snapping
    fixture.annotations.setSelectedAnnotations({ polygon });
    QVERIFY(fixture.press(fixture.device(corner)));
    QVERIFY(fixture.move(fixture.device(corner + QPointF(1.5, -1.5)), Qt::ControlModifier));
    QVERIFY(fixture.release(fixture.device(corner + QPointF(1.5, -1.5)), Qt::ControlModifier));

    vertices = fixture.numbers(polygon, "Vertices");
    QVERIFY(std::abs(vertices[4] - corner.x()) > 0.5);
    QVERIFY(std::abs(vertices[5] - corner.y()) > 0.5);
    QCOMPARE(fixture.modificationCount, 2);
}

void AnnotationSelectionTest::alignAndDistribute()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference first = builder.createAnnotationSquare(page, QRectF(50, 50, 40, 40), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    const PDFObjectReference second = builder.createAnnotationSquare(page, QRectF(120, 80, 40, 40), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    const PDFObjectReference third = builder.createAnnotationSquare(page, QRectF(220, 140, 40, 40), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ first, second, third });

    const std::map<QString, bool> actions = SelectionFixture::menuActions([&]() { fixture.press(fixture.device(QPointF(60, 60)), Qt::NoModifier, Qt::RightButton); });
    QVERIFY(actions.count("Align"));
    QVERIFY(actions.count("Common Properties"));

    // The gaps between the annotations are the same, the first and the last one stay
    fixture.annotations.distributeSelectedAnnotations(Qt::Horizontal);
    QCOMPARE(fixture.modificationCount, 1);
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(first), QRectF(50, 50, 40, 40), 0.01));
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(second), QRectF(135, 80, 40, 40), 0.01));
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(third), QRectF(220, 140, 40, 40), 0.01));

    fixture.annotations.distributeSelectedAnnotations(Qt::Vertical);
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(second), QRectF(135, 95, 40, 40), 0.01));

    // Alignment is given on the screen - the top of the screen is the top of the page
    fixture.annotations.alignSelectedAnnotations(PDFWidgetAnnotationManager::Alignment::Left);
    fixture.annotations.alignSelectedAnnotations(PDFWidgetAnnotationManager::Alignment::Top);
    for (const PDFObjectReference& annotation : { first, second, third })
    {
        QVERIFY(std::abs(fixture.rectangle(annotation).left() - 50.0) < 0.01);
        QVERIFY(std::abs(fixture.rectangle(annotation).bottom() - 180.0) < 0.01);
    }

    fixture.annotations.alignSelectedAnnotations(PDFWidgetAnnotationManager::Alignment::Right);
    fixture.annotations.alignSelectedAnnotations(PDFWidgetAnnotationManager::Alignment::Bottom);
    fixture.annotations.alignSelectedAnnotations(PDFWidgetAnnotationManager::Alignment::HorizontalCenter);
    fixture.annotations.alignSelectedAnnotations(PDFWidgetAnnotationManager::Alignment::VerticalCenter);
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(first), fixture.rectangle(third), 0.01));

    // A single annotation has nothing to be aligned to
    const int modificationCount = fixture.modificationCount;
    fixture.annotations.setSelectedAnnotations({ first });
    fixture.annotations.alignSelectedAnnotations(PDFWidgetAnnotationManager::Alignment::Left);
    QCOMPARE(fixture.modificationCount, modificationCount);
}

void AnnotationSelectionTest::keyboardEditsPoints()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference polygon = builder.createAnnotationPolygon(page, { QPointF(50, 50), QPointF(150, 50), QPointF(100, 150) }, 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ polygon });
    QCOMPARE(fixture.annotations.getActivePoint(), -1);

    // Alt + arrows select the point
    QVERIFY(fixture.key(Qt::Key_Left, Qt::AltModifier));
    QCOMPARE(fixture.annotations.getActivePoint(), 2);
    QVERIFY(fixture.key(Qt::Key_Right, Qt::AltModifier));
    QCOMPARE(fixture.annotations.getActivePoint(), 0);
    QVERIFY(fixture.key(Qt::Key_Right, Qt::AltModifier));
    QCOMPARE(fixture.annotations.getActivePoint(), 1);

    // Arrows move the point (not the whole annotation)
    QVERIFY(fixture.key(Qt::Key_Right));
    QVERIFY(fixture.key(Qt::Key_Up, Qt::ShiftModifier));
    std::vector<PDFReal> vertices = fixture.numbers(polygon, "Vertices");
    QVERIFY(std::abs(vertices[0] - 50.0) < 0.01 && std::abs(vertices[1] - 50.0) < 0.01);
    QVERIFY(std::abs(vertices[2] - 151.0) < 0.01 && std::abs(vertices[3] - 60.0) < 0.01);
    QCOMPARE(fixture.annotations.getActivePoint(), 1);

    // Insert adds a point behind the point, Delete removes the point
    QVERIFY(fixture.key(Qt::Key_Insert));
    QCOMPARE(fixture.numbers(polygon, "Vertices").size(), size_t(8));
    QCOMPARE(fixture.annotations.getActivePoint(), 2);
    QVERIFY(fixture.key(Qt::Key_Delete));
    QCOMPARE(fixture.numbers(polygon, "Vertices").size(), size_t(6));
    QCOMPARE(fixture.pageAnnotations().size(), size_t(1));

    // A triangle cannot lose a point, the annotation is not deleted instead of it
    QVERIFY(fixture.key(Qt::Key_Delete));
    QCOMPARE(fixture.numbers(polygon, "Vertices").size(), size_t(6));
    QCOMPARE(fixture.pageAnnotations().size(), size_t(1));

    // Escape ends the editing of the point, the next one clears the selection
    QVERIFY(fixture.key(Qt::Key_Escape));
    QCOMPARE(fixture.annotations.getActivePoint(), -1);
    QVERIFY(fixture.annotations.hasSelection());
    QVERIFY(fixture.key(Qt::Key_Escape));
    QVERIFY(!fixture.annotations.hasSelection());
}

void AnnotationSelectionTest::copyToPagesAndPasteInPlace()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    builder.appendPage(QRectF(0, 0, 300, 300));
    builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference note = builder.createAnnotationText(page, QRectF(50, 50, 20, 20), TextAnnotationIcon::Note, "Title", "Subject", "Contents", false);
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ note });

    // The annotation is copied with its popup window, its own page is skipped
    fixture.annotations.copySelectedAnnotationsToPages({ 0, 1, 2, 7 });
    QCOMPARE(fixture.modificationCount, 1);
    QCOMPARE(fixture.pageAnnotations(0).size(), size_t(2));
    QCOMPARE(fixture.pageAnnotations(1).size(), size_t(2));
    QCOMPARE(fixture.pageAnnotations(2).size(), size_t(2));
    QVERIFY(fixture.entry(fixture.pageAnnotations(1).front(), "Popup").isReference());

    fixture.annotations.copySelectedAnnotationsToPages({ 0 });
    QCOMPARE(fixture.modificationCount, 1);

    // Paste at the original position - the position of the cursor selects just the page
    fixture.annotations.copySelectedAnnotations();
    fixture.annotations.pasteAnnotations(fixture.device(QPointF(200, 200)), true);
    QCOMPARE(fixture.pageAnnotations(0).size(), size_t(4));
    const QRectF original = fixture.rectangle(note);
    const QRectF pasted = fixture.rectangle(fixture.annotations.getSelectedAnnotations().front());
    QVERIFY(SelectionFixture::fuzzyCompare(pasted, original, 0.01));
}

void AnnotationSelectionTest::commonProperties()
{
    TwoSquares squares;
    PDFDocumentBuilder builder(&squares.document);
    const PDFObjectReference locked = builder.createAnnotationSquare(squares.page, QRectF(200, 50, 40, 40), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    const PDFObjectReference note = builder.createAnnotationText(squares.page, QRectF(50, 200, 20, 20), TextAnnotationIcon::Note, "Title", "Subject", "Contents", false);
    SelectionFixture::setEntry(builder, locked, "F", PDFObject::createInteger(PDFAnnotation::Locked));
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ squares.first, squares.second, locked, note });

    fixture.annotations.setSelectedAnnotationsColor(Qt::red);
    fixture.annotations.setSelectedAnnotationsOpacity(0.5);
    fixture.annotations.setSelectedAnnotationsBorderWidth(3.0);
    fixture.annotations.setSelectedAnnotationsColor(QColor());
    QCOMPARE(fixture.modificationCount, 3);

    PDFDocumentDataLoaderDecorator loader(fixture.document.data());
    for (const PDFObjectReference& annotation : { squares.first, squares.second })
    {
        QVERIFY(fixture.numbers(annotation, "C") == (std::vector<PDFReal>{ 1.0, 0.0, 0.0 }));
        const PDFDictionary* dictionary = fixture.document->getDictionaryFromObject(fixture.document->getObjectByReference(annotation));
        QCOMPARE(loader.readNumberFromDictionary(dictionary, "CA", 1.0), 0.5);
        QCOMPARE(loader.readNumberFromDictionary(dictionary, "ca", 1.0), 0.5);
        QCOMPARE(loader.readNumberFromDictionary(fixture.document->getDictionaryFromObject(dictionary->get("BS")), "W", 0.0), 3.0);
    }

    // Locked annotation is skipped, a sticky note has no border
    QVERIFY(fixture.numbers(locked, "C") != (std::vector<PDFReal>{ 1.0, 0.0, 0.0 }));
    QVERIFY(fixture.numbers(note, "C") == (std::vector<PDFReal>{ 1.0, 0.0, 0.0 }));
    QVERIFY(fixture.entry(note, "BS").isNull());
}

void AnnotationSelectionTest::annotationRectangleTransformsGeometry()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 400, 400));
    const PDFObjectReference line = builder.createAnnotationLine(page, QRectF(0, 0, 300, 300), QPointF(50, 150), QPointF(150, 150), 1.0, Qt::red, Qt::blue,
                                                                 "Title", "Subject", "", AnnotationLineEnding::None, AnnotationLineEnding::None);
    const PDFObjectReference note = builder.createAnnotationText(page, QRectF(50, 50, 20, 20), TextAnnotationIcon::Note, "Title", "Subject", "Contents", false);
    SelectionFixture fixture(builder.build());

    // The points of the line follow the rectangle. The rectangle is the line with a margin (the
    // width of the line), which is not scaled - the rectangle is exactly, what has been asked for.
    const QRectF lineRectangle = fixture.rectangle(line);
    const QRectF newLineRectangle(lineRectangle.left() + 100.0, lineRectangle.top() + 50.0, lineRectangle.width() * 2.0, lineRectangle.height());
    const PDFReal margin = 50.0 - lineRectangle.left();
    QVERIFY(margin > 0.0);
    QVERIFY(fixture.annotations.setAnnotationRectangle(line, newLineRectangle));
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(line), newLineRectangle, 0.001));
    const std::vector<PDFReal> points = fixture.numbers(line, "L");
    QVERIFY(std::abs(points[0] - (newLineRectangle.left() + margin)) < 0.01);
    QVERIFY(std::abs(points[2] - (newLineRectangle.right() - margin)) < 0.01);
    QVERIFY(std::abs(points[1] - 200.0) < 0.01);

    // A sticky note cannot be resized, so it is moved to the center of the rectangle
    const QRectF noteRectangle = fixture.rectangle(note);
    QVERIFY(fixture.annotations.setAnnotationRectangle(note, QRectF(100, 100, 200, 100)));
    QVERIFY(SelectionFixture::fuzzyCompare(QRectF(QPointF(), fixture.rectangle(note).size()), QRectF(QPointF(), noteRectangle.size()), 0.01));
    QVERIFY(QLineF(fixture.rectangle(note).center(), QPointF(200, 150)).length() < 0.01);

    QVERIFY(!fixture.annotations.setAnnotationRectangle(note, QRectF()));
    QVERIFY(!fixture.annotations.setAnnotationRectangle(PDFObjectReference(), QRectF(100, 100, 200, 100)));
    QCOMPARE(fixture.modificationCount, 2);
}

void AnnotationSelectionTest::geometryDialog()
{
    using Manipulator = PDFAnnotationManipulator;

    Manipulator::EditablePoints points;
    points.points = { QPointF(10, 10), QPointF(110, 10) };
    points.minimalCount = 2;
    points.maximalCount = 2;

    // Annotation, which supports everything
    const Manipulator::Capabilities all = Manipulator::Move | Manipulator::Resize | Manipulator::RotateRightAngle | Manipulator::RotateArbitrary | Manipulator::Mirror | Manipulator::EditPoints;
    {
        PDFAnnotationGeometryDialog dialog(QRectF(5, 5, 110, 10), points, all, nullptr);
        QVERIFY(!dialog.isRectangleChanged());
        QVERIFY(!dialog.isPointsChanged());
        QVERIFY(dialog.getLineInfo().contains("100"));

        dialog.setRectangle(QRectF(20, 30, 220, 40));
        QVERIFY(dialog.isRectangleChanged());
        QVERIFY(SelectionFixture::fuzzyCompare(dialog.getRectangle(), QRectF(20, 30, 220, 40), 0.001));

        dialog.setRotation(33.5);
        QCOMPARE(dialog.getRotation(), 33.5);
    }

    // Units - the values are converted, the geometry stays in the page units
    {
        PDFAnnotationGeometryDialog dialog(QRectF(72, 72, 144, 72), points, all, nullptr);
        dialog.setUnit(2);
        QVERIFY(!dialog.isRectangleChanged());
        dialog.setRectangle(QRectF(72, 72, 288, 72));
        QVERIFY(SelectionFixture::fuzzyCompare(dialog.getRectangle(), QRectF(72, 72, 288, 72), 0.1));
    }

    // Points - the rectangle cannot be edited together with them
    {
        PDFAnnotationGeometryDialog dialog(QRectF(5, 5, 110, 10), points, all, nullptr);
        dialog.setPoint(1, QPointF(210, 60));
        dialog.setPoint(5, QPointF(0, 0));
        QVERIFY(dialog.isPointsChanged());
        QVERIFY(!dialog.isRectangleChanged());
        QVERIFY(dialog.getPoints() == (std::vector<QPointF>{ QPointF(10, 10), QPointF(210, 60) }));
    }

    // Annotation, which can be rotated only by the right angle
    {
        PDFAnnotationGeometryDialog dialog(QRectF(5, 5, 110, 10), Manipulator::EditablePoints(), Manipulator::Move | Manipulator::Resize | Manipulator::RotateRightAngle, nullptr);
        dialog.setRotation(100.0);
        QCOMPARE(dialog.getRotation(), 90.0);
        QVERIFY(dialog.getPoints().empty());
    }

    // Annotation, which can only be moved
    {
        PDFAnnotationGeometryDialog dialog(QRectF(5, 5, 20, 20), Manipulator::EditablePoints(), Manipulator::Capabilities(Manipulator::Move), nullptr);
        dialog.setRectangle(QRectF(50, 60, 200, 200));
        dialog.setRotation(45.0);
        QVERIFY(SelectionFixture::fuzzyCompare(dialog.getRectangle(), QRectF(50, 60, 20, 20), 0.001));
        QCOMPARE(dialog.getRotation(), 0.0);
    }
}

void AnnotationSelectionTest::geometryDialogReferencePointAndSegments()
{
    using Manipulator = PDFAnnotationManipulator;
    using ReferencePoint = PDFAnnotationGeometryDialog::ReferencePoint;
    const Manipulator::Capabilities all = Manipulator::Move | Manipulator::Resize | Manipulator::RotateRightAngle | Manipulator::RotateArbitrary | Manipulator::Mirror | Manipulator::EditPoints;

    // The reference point stays, when the size is changed. The y axis points upwards.
    {
        PDFAnnotationGeometryDialog dialog(QRectF(0, 0, 100, 50), Manipulator::EditablePoints(), all, nullptr);
        QCOMPARE(dialog.getReferencePoint(QRectF(0, 0, 100, 50)), QPointF(50, 25));
        dialog.setSize(QSizeF(200, 50));
        QVERIFY(dialog.isRectangleChanged());
        QVERIFY(SelectionFixture::fuzzyCompare(dialog.getRectangle(), QRectF(-50, 0, 200, 50), 0.001));

        dialog.setReferencePoint(ReferencePoint::BottomLeft);
        QCOMPARE(dialog.getReferencePoint(dialog.getRectangle()), QPointF(-50, 0));
        QVERIFY(SelectionFixture::fuzzyCompare(dialog.getRectangle(), QRectF(-50, 0, 200, 50), 0.001));
        dialog.setSize(QSizeF(100, 100));
        QVERIFY(SelectionFixture::fuzzyCompare(dialog.getRectangle(), QRectF(-50, 0, 100, 100), 0.001));

        dialog.setReferencePoint(ReferencePoint::TopRight);
        QCOMPARE(dialog.getReferencePoint(dialog.getRectangle()), QPointF(50, 100));
        dialog.setSize(QSizeF(50, 20));
        QVERIFY(SelectionFixture::fuzzyCompare(dialog.getRectangle(), QRectF(0, 80, 50, 20), 0.001));

        // The whole rectangle is set regardless of the reference point
        dialog.setReferencePoint(ReferencePoint::Right);
        dialog.setRectangle(QRectF(10, 20, 30, 40));
        QVERIFY(SelectionFixture::fuzzyCompare(dialog.getRectangle(), QRectF(10, 20, 30, 40), 0.001));
    }

    // Length and angle of the line are typed directly - the start of the line stays
    {
        Manipulator::EditablePoints line;
        line.points = { QPointF(10, 10), QPointF(110, 10) };
        line.minimalCount = 2;
        line.maximalCount = 2;

        PDFAnnotationGeometryDialog dialog(QRectF(5, 5, 110, 10), line, all, nullptr);
        dialog.setSegmentLength(50.0);
        QVERIFY(dialog.isPointsChanged());
        QVERIFY(!dialog.isRectangleChanged());
        QVERIFY(QLineF(dialog.getPoints()[1], QPointF(60, 10)).length() < 0.001);

        dialog.setSegmentAngle(90.0);
        QVERIFY(QLineF(dialog.getPoints()[0], QPointF(10, 10)).length() < 0.001);
        QVERIFY(QLineF(dialog.getPoints()[1], QPointF(10, 60)).length() < 0.001);
        QVERIFY(dialog.getLineInfo().contains("90"));

        // The length is typed in the selected unit
        dialog.setUnit(2);
        dialog.setSegmentLength(144.0);
        QVERIFY(QLineF(dialog.getPoints()[1], QPointF(10, 154)).length() < 0.01);
    }

    // The closing segment of a polygon ends at its first point
    {
        Manipulator::EditablePoints polygon;
        polygon.points = { QPointF(0, 0), QPointF(100, 0), QPointF(100, 100) };
        polygon.isClosed = true;
        polygon.minimalCount = 3;

        PDFAnnotationGeometryDialog dialog(QRectF(0, 0, 100, 100), polygon, all, nullptr);
        dialog.setSegment(2);
        QVERIFY(dialog.getLineInfo().contains("141"));
        dialog.setSegmentAngle(180.0);
        dialog.setSegmentLength(100.0);
        QVERIFY(QLineF(dialog.getPoints()[0], QPointF(0, 100)).length() < 0.001);
        QVERIFY(QLineF(dialog.getPoints()[2], QPointF(100, 100)).length() < 0.001);

        dialog.setSegment(7);
        dialog.setSegment(1);
        QVERIFY(dialog.getLineInfo().contains("100"));
    }

    // Points of an annotation, which does not allow to edit them, are read only
    {
        Manipulator::EditablePoints line;
        line.points = { QPointF(10, 10), QPointF(110, 10) };
        PDFAnnotationGeometryDialog dialog(QRectF(5, 5, 110, 10), line, Manipulator::Move | Manipulator::Resize, nullptr);
        QVERIFY(!dialog.isPointsChanged());
        QVERIFY(dialog.getLineInfo().contains("100"));
    }
}

void AnnotationSelectionTest::geometryDialogFromMenu()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference line = builder.createAnnotationLine(page, QRectF(0, 0, 300, 300), QPointF(50, 150), QPointF(150, 150), 1.0, Qt::red, Qt::blue,
                                                                 "Title", "Subject", "", AnnotationLineEnding::None, AnnotationLineEnding::None);
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(50, 50, 60, 40), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture fixture(builder.build());

    // The length and the angle of the line are typed in the dialog
    fixture.annotations.setSelectedAnnotations({ line });
    auto showLineMenu = [&]() { fixture.press(fixture.device(QPointF(100, 150)), Qt::NoModifier, Qt::RightButton); };
    QVERIFY(SelectionFixture::triggerMenuAction(showLineMenu, "Geometry...", [](QDialog* dialog)
    {
        PDFAnnotationGeometryDialog* geometryDialog = qobject_cast<PDFAnnotationGeometryDialog*>(dialog);
        if (!geometryDialog)
        {
            dialog->reject();
            return;
        }
        geometryDialog->setSegmentLength(80.0);
        geometryDialog->setSegmentAngle(90.0);
        geometryDialog->accept();
    }));
    QCOMPARE(fixture.modificationCount, 1);
    const std::vector<PDFReal> points = fixture.numbers(line, "L");
    QVERIFY(std::abs(points[0] - 50.0) < 0.01 && std::abs(points[1] - 150.0) < 0.01);
    QVERIFY(std::abs(points[2] - 50.0) < 0.01 && std::abs(points[3] - 230.0) < 0.01);

    // The square is rotated around its corner
    fixture.annotations.setSelectedAnnotations({ square });
    auto showSquareMenu = [&]() { fixture.press(fixture.device(QPointF(80, 70)), Qt::NoModifier, Qt::RightButton); };
    QVERIFY(SelectionFixture::triggerMenuAction(showSquareMenu, "Geometry...", [](QDialog* dialog)
    {
        PDFAnnotationGeometryDialog* geometryDialog = qobject_cast<PDFAnnotationGeometryDialog*>(dialog);
        if (!geometryDialog)
        {
            dialog->reject();
            return;
        }
        geometryDialog->setReferencePoint(PDFAnnotationGeometryDialog::ReferencePoint::BottomLeft);
        geometryDialog->setRotation(-90.0);
        geometryDialog->accept();
    }));
    QCOMPARE(fixture.modificationCount, 2);

    // Counterclockwise rotation around the point (50, 50)
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(square), QRectF(10, 50, 40, 60), 0.01));

    // The dialog is cancelled
    QVERIFY(SelectionFixture::triggerMenuAction([&]() { fixture.press(fixture.device(QPointF(30, 80)), Qt::NoModifier, Qt::RightButton); }, "Geometry...", nullptr));
    QVERIFY(!SelectionFixture::triggerMenuAction([&]() { fixture.press(fixture.device(QPointF(30, 80)), Qt::NoModifier, Qt::RightButton); }, "No Such Action", nullptr));
    QCOMPARE(fixture.modificationCount, 2);
}

void AnnotationSelectionTest::editWindowChangesShape()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference polygon = builder.createAnnotationPolygon(page, { QPointF(50, 50), QPointF(110, 50), QPointF(110, 90), QPointF(50, 90) }, 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ polygon });
    const QRectF oldRectangle = fixture.rectangle(polygon);

    // Edit... opens the simplified window: the line color and width are changed, OK
    bool isEdited = false;
    auto onDialog = [&isEdited](QDialog* dialog)
    {
        PDFAnnotationPropertiesDialog* propertiesDialog = qobject_cast<PDFAnnotationPropertiesDialog*>(dialog);
        PDFColorButton* strokeColorButton = dialog->findChild<PDFColorButton*>("strokeColorButton");
        QDoubleSpinBox* widthSpinBox = dialog->findChild<QDoubleSpinBox*>("borderWidthSpinBox");
        if (!propertiesDialog || !strokeColorButton || !widthSpinBox)
        {
            dialog->reject();
            return;
        }

        strokeColorButton->setColor(Qt::red);
        widthSpinBox->setValue(3.0);
        isEdited = true;
        dialog->accept();
    };
    auto showMenu = [&]() { fixture.press(fixture.device(QPointF(80, 70)), Qt::NoModifier, Qt::RightButton); };
    QVERIFY(SelectionFixture::triggerMenuAction(showMenu, "Edit...", onDialog));
    QVERIFY(isEdited);
    QCOMPARE(fixture.modificationCount, 1);

    const PDFAnnotationProperties properties = PDFAnnotationManipulator::getProperties(&fixture.document->getStorage(), polygon);
    QCOMPARE(properties.strokeColor.rgb(), QColor(Qt::red).rgb());
    QCOMPARE(properties.borderWidth, 3.0);
    QCOMPARE(properties.fillColor.rgb(), QColor(Qt::yellow).rgb());
    QCOMPARE(fixture.contents(polygon), QString("Contents"));
    QCOMPARE(fixture.numbers(polygon, "Vertices").size(), size_t(8));
    Q_UNUSED(oldRectangle);

    // The window is cancelled: nothing changes
    QVERIFY(SelectionFixture::triggerMenuAction(showMenu, "Edit...", nullptr));
    QCOMPARE(fixture.modificationCount, 1);

    // OK without a change: the document is not modified
    QVERIFY(SelectionFixture::triggerMenuAction(showMenu, "Edit...", [](QDialog* dialog) { dialog->accept(); }));
    QCOMPARE(fixture.modificationCount, 1);
}

void AnnotationSelectionTest::polylineCanBeFilled()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference polyline = builder.createAnnotationPolyline(page, QPolygonF({ QPointF(50, 50), QPointF(150, 50), QPointF(100, 150) }), 1.0, QColor(), Qt::red,
                                                                         "Title", QString(), QString(), AnnotationLineEnding::None, AnnotationLineEnding::None);
    SelectionFixture fixture(builder.build());

    // The Fill of the style toolbar fills the selected polyline like the other shapes
    fixture.annotations.setSelectedAnnotations({ polyline });
    QVERIFY(fixture.annotations.canFillSelectedAnnotations());
    fixture.annotations.setSelectedAnnotationsFillColor([](const PDFAnnotation*) { return QColor(Qt::yellow); });
    QCOMPARE(fixture.modificationCount, 1);
    QCOMPARE(fixture.annotations.getSelectedAnnotationsFillColor().rgb(), QColor(Qt::yellow).rgb());

    // Filled, it is hit on its area (closed by the invisible edge)
    fixture.annotations.setSelectedAnnotations({});
    fixture.click(fixture.device(QPointF(100, 80)));
    QVERIFY(fixture.annotations.isAnnotationSelected(polyline));
}

void AnnotationSelectionTest::noteWindowEditsComment()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference note = builder.createAnnotationText(page, QRectF(150, 150, 24, 24), TextAnnotationIcon::Comment, "Title", QString(), "Old comment", false);
    const PDFObjectReference highlight = builder.createAnnotationHighlight(page, QRectF(30, 30, 80, 12), Qt::yellow);
    SelectionFixture fixture(builder.build());

    // F2 opens the window of the selected sticky note: comment, color and opacity
    auto runWithDialog = [](const std::function<void()>& action, const std::function<void(QDialog*)>& onDialog)
    {
        bool isShown = false;
        QTimer timer;
        QObject::connect(&timer, &QTimer::timeout, [&]()
        {
            if (QDialog* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget()))
            {
                if (!isShown)
                {
                    isShown = true;
                    onDialog(dialog);
                }
            }
        });
        timer.start(20);
        action();
        timer.stop();
        return isShown;
    };

    fixture.annotations.setSelectedAnnotations({ note });
    QVERIFY(runWithDialog([&]() { fixture.key(Qt::Key_F2); }, [](QDialog* dialog)
    {
        QPlainTextEdit* textEdit = dialog->findChild<QPlainTextEdit*>("textEdit");
        PDFColorButton* colorButton = dialog->findChild<PDFColorButton*>("strokeColorButton");
        QSlider* opacitySlider = dialog->findChild<QSlider*>("opacitySlider");
        if (!textEdit || textEdit->isHidden() || textEdit->toPlainText() != "Old comment" || !colorButton || !opacitySlider ||
            dialog->windowTitle() != "Edit Note" || !dialog->findChild<QPushButton*>("fontButton")->isHidden())
        {
            dialog->reject();
            return;
        }
        textEdit->setPlainText("New comment");
        colorButton->setColor(Qt::blue);
        opacitySlider->setValue(50);
        dialog->accept();
    }));
    QCOMPARE(fixture.modificationCount, 1);
    QCOMPARE(fixture.contents(note), QString("New comment"));
    const PDFAnnotationProperties noteProperties = PDFAnnotationManipulator::getProperties(&fixture.document->getStorage(), note);
    QCOMPARE(noteProperties.strokeColor.rgb(), QColor(Qt::blue).rgb());
    QCOMPARE(noteProperties.strokeOpacity, 0.5);

    // A text markup: color and opacity
    fixture.annotations.setSelectedAnnotations({ highlight });
    QVERIFY(runWithDialog([&]() { fixture.key(Qt::Key_F2); }, [](QDialog* dialog)
    {
        PDFColorButton* colorButton = dialog->findChild<PDFColorButton*>("strokeColorButton");
        if (dialog->windowTitle() != "Edit Text Markup" || !colorButton || !dialog->findChild<QPlainTextEdit*>("textEdit")->isHidden())
        {
            dialog->reject();
            return;
        }
        colorButton->setColor(Qt::green);
        dialog->accept();
    }));
    QCOMPARE(fixture.modificationCount, 2);
    QCOMPARE(PDFAnnotationManipulator::getProperties(&fixture.document->getStorage(), highlight).strokeColor.rgb(), QColor(Qt::green).rgb());
}

void AnnotationSelectionTest::annotationsWithoutPropertiesHaveNoEdit()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference stamp = builder.createAnnotationStamp(page, QRectF(20, 20, 120, 40), Stamp::Approved, "Title", "Subject", "Contents");
    const PDFObjectReference link = builder.createAnnotationLink(page, QRectF(20, 200, 100, 20), "https://example.com", LinkHighlightMode::Invert);
    SelectionFixture fixture(builder.build());

    // A stamp (an image) has no properties of the simplified window: no Edit..., F2 does nothing
    fixture.annotations.setSelectedAnnotations({ stamp });
    std::map<QString, bool> actions = SelectionFixture::menuActions([&]() { fixture.press(fixture.device(QPointF(80, 40)), Qt::NoModifier, Qt::RightButton); });
    QVERIFY(!actions.empty());
    QVERIFY(!actions.count("Edit..."));
    QVERIFY(actions.count("Delete"));

    QString dialogClass;
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, [&]()
    {
        if (QDialog* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget()))
        {
            dialogClass = dialog->metaObject()->className();
            dialog->reject();
        }
    });
    timer.start(20);
    fixture.annotations.setSelectedAnnotations({ stamp });
    fixture.key(Qt::Key_F2);
    timer.stop();
    QCOMPARE(dialogClass, QString());
    QCOMPARE(fixture.modificationCount, 0);

    actions = SelectionFixture::menuActions([&]() { fixture.annotations.showAnnotationMenu(link, page, QPoint(100, 100)); });
    QVERIFY(!actions.count("Edit..."));

    auto hasProperties = [&fixture](PDFObjectReference annotation)
    {
        const PDFAnnotationPtr parsed = PDFAnnotation::parse(&fixture.document->getStorage(), annotation);
        return PDFWidgetAnnotationManager::hasEditableProperties(parsed.data());
    };
    QVERIFY(!hasProperties(stamp));
    QVERIFY(!hasProperties(link));
}

void AnnotationSelectionTest::partsAreDrawnByMouse()
{
    using PartEdit = PDFWidgetAnnotationManager::PartEdit;

    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference ink = builder.createAnnotationInk(page, Polygons{ QPolygonF({ QPointF(50, 100), QPointF(250, 100) }) }, 2.0, Qt::black, "Title", "Subject", "Contents");
    const PDFObjectReference highlight = builder.createAnnotationHighlight(page, QRectF(50, 250, 100, 12), Qt::yellow);
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(200, 200, 50, 30), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture fixture(builder.build());

    auto partCount = [&fixture](PDFObjectReference annotation)
    {
        return PDFAnnotationManipulator::getParts(&fixture.document->getStorage(), annotation).shapes.size();
    };

    auto render = [&fixture]()
    {
        QImage image(fixture.widget.getDrawWidget()->getWidget()->size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::white);
        QPainter painter(&image);
        fixture.annotations.drawPostRendering(&painter, image.rect());
        return image;
    };

    // The edit needs a single selected annotation, which has the parts
    QVERIFY(!fixture.annotations.beginPartEdit(PartEdit::AddStroke));
    fixture.annotations.setSelectedAnnotations({ square });
    QVERIFY(!fixture.annotations.beginPartEdit(PartEdit::AddStroke));
    fixture.annotations.setSelectedAnnotations({ ink });
    QVERIFY(!fixture.annotations.beginPartEdit(PartEdit::None));
    QVERIFY(!fixture.annotations.beginPartEdit(PartEdit::AddMarkedAreas));
    QCOMPARE(fixture.annotations.getPartEdit(), PartEdit::None);

    // The menu offers it
    std::map<QString, bool> actions = SelectionFixture::menuActions([&]() { fixture.press(fixture.device(QPointF(150, 100)), Qt::NoModifier, Qt::RightButton); });
    QVERIFY(actions.count("Add Stroke"));
    QVERIFY(actions.count("Erase Stroke at This Place"));
    QVERIFY(!actions.count("Add Marked Text or Area"));

    // Escape cancels the edit, the selection stays
    QVERIFY(fixture.annotations.beginPartEdit(PartEdit::AddStroke));
    QCOMPARE(fixture.annotations.getPartEdit(), PartEdit::AddStroke);
    QVERIFY(fixture.key(Qt::Key_Escape));
    QCOMPARE(fixture.annotations.getPartEdit(), PartEdit::None);
    QVERIFY(fixture.annotations.isAnnotationSelected(ink));

    // A new stroke is drawn by the mouse (even over another annotation, which is not selected by it)
    QVERIFY(SelectionFixture::triggerMenuAction([&]() { fixture.press(fixture.device(QPointF(150, 100)), Qt::NoModifier, Qt::RightButton); }, "Add Stroke", nullptr));
    QCOMPARE(fixture.annotations.getPartEdit(), PartEdit::AddStroke);
    QVERIFY(fixture.move(fixture.device(QPointF(190, 190)), Qt::NoModifier, Qt::NoButton));
    QVERIFY(fixture.press(fixture.device(QPointF(190, 190))));
    for (int i = 1; i <= 8; ++i)
    {
        QVERIFY(fixture.move(fixture.device(QPointF(190 + 10 * i, 190 + 5 * i))));
    }
    const QImage strokeImage = render();
    QVERIFY(fixture.release(fixture.device(QPointF(270, 230))));
    QCOMPARE(fixture.modificationCount, 1);
    QCOMPARE(fixture.annotations.getPartEdit(), PartEdit::None);
    QVERIFY(fixture.annotations.isAnnotationSelected(ink));
    QVERIFY(!fixture.annotations.isAnnotationSelected(square));
    QCOMPARE(partCount(ink), size_t(2));

    const QPolygonF newStroke = PDFAnnotationManipulator::getParts(&fixture.document->getStorage(), ink).shapes.back();
    QVERIFY(newStroke.size() >= 5);
    QVERIFY(QLineF(newStroke.front(), QPointF(190, 190)).length() < 2.0);
    QVERIFY(QLineF(newStroke.back(), QPointF(270, 230)).length() < 2.0);

    // The stroke is displayed, when it is drawn
    const QPoint onStroke = fixture.device(QPointF(230, 210));
    bool hasStrokePixel = false;
    for (int dx = -3; dx <= 3 && !hasStrokePixel; ++dx)
    {
        for (int dy = -3; dy <= 3 && !hasStrokePixel; ++dy)
        {
            const QColor color = strokeImage.pixelColor(onStroke + QPoint(dx, dy));
            hasStrokePixel = color.red() > color.green() + 40 && color.red() > color.blue() + 40;
        }
    }
    QVERIFY(hasStrokePixel);

    // A click draws nothing, the edit is finished
    QVERIFY(fixture.annotations.beginPartEdit(PartEdit::AddStroke));
    QVERIFY(fixture.press(fixture.device(QPointF(20, 20))));
    QVERIFY(fixture.release(fixture.device(QPointF(20, 20))));
    QCOMPARE(fixture.modificationCount, 1);
    QCOMPARE(fixture.annotations.getPartEdit(), PartEdit::None);

    // The press out of the page cancels the edit
    QVERIFY(fixture.annotations.beginPartEdit(PartEdit::AddStroke));
    fixture.press(QPoint(-50, -50));
    fixture.release(QPoint(-50, -50));
    QCOMPARE(fixture.annotations.getPartEdit(), PartEdit::None);
    QCOMPARE(fixture.modificationCount, 1);

    // Another area is marked (there is no text on the page, so the area itself is marked)
    fixture.annotations.setSelectedAnnotations({ highlight });
    QVERIFY(!fixture.annotations.beginPartEdit(PartEdit::AddStroke));
    actions = SelectionFixture::menuActions([&]() { fixture.press(fixture.device(QPointF(100, 256)), Qt::NoModifier, Qt::RightButton); });
    QVERIFY(actions.count("Add Marked Text or Area"));
    QVERIFY(actions.count("Mark Another Text or Area Instead"));
    QVERIFY(!actions.count("Add Stroke"));

    QVERIFY(fixture.annotations.beginPartEdit(PartEdit::AddMarkedAreas));
    QVERIFY(fixture.press(fixture.device(QPointF(50, 230))));
    QVERIFY(fixture.move(fixture.device(QPointF(120, 218))));
    render();
    QVERIFY(fixture.release(fixture.device(QPointF(120, 218))));
    QCOMPARE(fixture.modificationCount, 2);
    QCOMPARE(partCount(highlight), size_t(2));
    QVERIFY(SelectionFixture::fuzzyCompare(PDFAnnotationManipulator::getParts(&fixture.document->getStorage(), highlight).shapes.back().boundingRect(), QRectF(50, 218, 70, 12), 2.0));

    // Another area is marked instead
    QVERIFY(fixture.annotations.beginPartEdit(PartEdit::ReplaceMarkedAreas));
    QVERIFY(fixture.press(fixture.device(QPointF(60, 180))));
    QVERIFY(fixture.move(fixture.device(QPointF(160, 168))));
    QVERIFY(fixture.release(fixture.device(QPointF(160, 168))));
    QCOMPARE(fixture.modificationCount, 3);
    QCOMPARE(partCount(highlight), size_t(1));
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(highlight), QRectF(60, 168, 100, 12), 3.0));

    // Nothing is marked
    QVERIFY(fixture.annotations.beginPartEdit(PartEdit::ReplaceMarkedAreas));
    QVERIFY(fixture.press(fixture.device(QPointF(60, 100))));
    QVERIFY(fixture.release(fixture.device(QPointF(60, 100))));
    QCOMPARE(fixture.modificationCount, 3);
    QCOMPARE(partCount(highlight), size_t(1));

    QVERIFY(fixture.annotations.getMarkedShapes(0, QPointF(10, 10), QPointF(10.5, 40)).empty());
    QCOMPARE(fixture.annotations.getMarkedShapes(0, QPointF(10, 40), QPointF(30, 10)), (std::vector<QPolygonF>{ QPolygonF({ QPointF(10, 40), QPointF(30, 40), QPointF(30, 10), QPointF(10, 10) }) }));

    // Functions of the manager
    QVERIFY(!fixture.annotations.addAnnotationParts(highlight, { }));
    QVERIFY(!fixture.annotations.addAnnotationParts(highlight, { QPolygonF({ QPointF(0, 0), QPointF(1, 1) }) }));
    QVERIFY(!fixture.annotations.addAnnotationParts(PDFObjectReference(), { QPolygonF({ QPointF(0, 0), QPointF(1, 1) }) }));
    QVERIFY(!fixture.annotations.setAnnotationParts(highlight, { }));
    QVERIFY(!fixture.annotations.setAnnotationParts(PDFObjectReference(), { }));
    QCOMPARE(fixture.modificationCount, 3);
}

void AnnotationSelectionTest::inkIsErasedAndItsPointsAreEdited()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference ink = builder.createAnnotationInk(page, Polygons{ QPolygonF({ QPointF(50, 100), QPointF(250, 100) }), QPolygonF({ QPointF(50, 200), QPointF(150, 250), QPointF(250, 200) }) },
                                                               2.0, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ ink });

    auto getShapes = [&]() { return PDFAnnotationManipulator::getParts(&fixture.document->getStorage(), ink).shapes; };

    // The stroke is erased at the place of the menu, so it is split
    QVERIFY(SelectionFixture::triggerMenuAction([&]() { fixture.press(fixture.device(QPointF(150, 100)), Qt::NoModifier, Qt::RightButton); }, "Erase Stroke at This Place", nullptr));
    QCOMPARE(fixture.modificationCount, 1);
    Polygons shapes = getShapes();
    QCOMPARE(shapes.size(), size_t(3));
    QVERIFY(shapes[0].back().x() < 150.0 && shapes[0].back().x() > 120.0);
    QVERIFY(shapes[1].front().x() > 150.0 && shapes[1].front().x() < 180.0);

    QVERIFY(!fixture.annotations.eraseAnnotationInk(ink, QPointF(10, 10), 3.0));
    QVERIFY(!fixture.annotations.eraseAnnotationInk(PDFObjectReference(), QPointF(10, 10), 3.0));
    QVERIFY(fixture.annotations.eraseAnnotationInk(ink, QPointF(250, 100), 10.0));
    QCOMPARE(fixture.modificationCount, 2);

    // Points of the strokes are dragged
    shapes = getShapes();
    const QPointF vertex = shapes.back()[1];
    QVERIFY(QLineF(vertex, QPointF(150, 250)).length() < 0.01);
    QVERIFY(fixture.press(fixture.device(vertex)));
    QVERIFY(fixture.move(fixture.device(QPointF(150, 280)), Qt::ControlModifier));

    QImage image(fixture.widget.getDrawWidget()->getWidget()->size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::white);
    {
        QPainter painter(&image);
        fixture.annotations.drawPostRendering(&painter, image.rect());
    }

    QVERIFY(fixture.release(fixture.device(QPointF(150, 280)), Qt::ControlModifier));
    QCOMPARE(fixture.modificationCount, 3);

    const Polygons editedShapes = getShapes();
    QCOMPARE(editedShapes.size(), shapes.size());
    QVERIFY(QLineF(editedShapes.back()[1], QPointF(150, 280)).length() < 2.0);
    QCOMPARE(editedShapes.back()[0], shapes.back()[0]);
    QCOMPARE(editedShapes.front(), shapes.front());

    // Points of an ink cannot be inserted, nor removed
    std::map<QString, bool> actions = SelectionFixture::menuActions([&]() { fixture.press(fixture.device(editedShapes.back()[1]), Qt::NoModifier, Qt::RightButton); });
    QVERIFY(!actions.count("Delete Point") || !actions["Delete Point"]);
}

void AnnotationSelectionTest::handlesOfLongMarkupAreNearCursor()
{
    // Text markup with forty marked lines
    QPolygonF quadrilaterals;
    for (int i = 0; i < 40; ++i)
    {
        const qreal bottom = 20.0 + i * 6.0;
        quadrilaterals << QPointF(50, bottom + 5) << QPointF(250, bottom + 5) << QPointF(50, bottom) << QPointF(250, bottom);
    }

    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference highlight = builder.createAnnotationHighlight(page, quadrilaterals, Qt::yellow);
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ highlight });

    // Returns the count of the red pixels (handles of the points) around the place
    auto countHandlePixels = [&fixture](const QPointF& pagePoint)
    {
        QImage image(fixture.widget.getDrawWidget()->getWidget()->size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::white);
        {
            QPainter painter(&image);
            fixture.annotations.drawPostRendering(&painter, image.rect());
        }

        int count = 0;
        const QPoint center = fixture.device(pagePoint);
        for (int dx = -4; dx <= 4; ++dx)
        {
            for (int dy = -4; dy <= 4; ++dy)
            {
                const QColor color = image.pixelColor(center + QPoint(dx, dy));
                count += (color.red() > 180 && color.green() < 80 && color.blue() < 80) ? 1 : 0;
            }
        }
        return count;
    };

    // The handles near to the cursor are displayed, all the handles can be dragged
    fixture.move(fixture.device(QPointF(50, 22)), Qt::NoModifier, Qt::NoButton);
    QVERIFY(countHandlePixels(QPointF(50, 22.5)) > 0);
    QCOMPARE(countHandlePixels(QPointF(50, 20.0 + 39 * 6.0 + 2.5)), 0);

    fixture.move(fixture.device(QPointF(250, 20.0 + 39 * 6.0 + 2.5)), Qt::NoModifier, Qt::NoButton);
    QVERIFY(countHandlePixels(QPointF(250, 20.0 + 39 * 6.0 + 2.5)) > 0);
    QCOMPARE(countHandlePixels(QPointF(50, 22.5)), 0);

    QVERIFY(fixture.press(fixture.device(QPointF(250, 20.0 + 39 * 6.0 + 2.5))));
    QVERIFY(fixture.move(fixture.device(QPointF(200, 20.0 + 39 * 6.0 + 2.5)), Qt::ControlModifier));
    QVERIFY(fixture.release(fixture.device(QPointF(200, 20.0 + 39 * 6.0 + 2.5)), Qt::ControlModifier));
    QCOMPARE(fixture.modificationCount, 1);

    const std::vector<PDFReal> quadPoints = fixture.numbers(highlight, "QuadPoints");
    QCOMPARE(quadPoints.size(), size_t(320));
    QVERIFY(std::abs(quadPoints[39 * 8 + 2] - 200.0) < 2.0);
    QVERIFY(std::abs(quadPoints[38 * 8 + 2] - 250.0) < 0.01);
}

void AnnotationSelectionTest::replyIsWrittenInPopup()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    // inkpage: a stroke of the pen (the shapes have no popup window and no reply)
    const PDFObjectReference stroke = builder.createAnnotationInk(page, QPolygonF({ QPointF(50, 70), QPointF(80, 70), QPointF(110, 70) }), 4.0, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ stroke });

    auto showMenu = [&]() { fixture.press(fixture.device(QPointF(80, 70)), Qt::NoModifier, Qt::RightButton); };

    // The reply is written in the popup window of the annotation
    bool isReplyWritten = false;
    QVERIFY(SelectionFixture::triggerMenuAction(showMenu, "Show Popup Window", [&isReplyWritten](QDialog* dialog)
    {
        QTextEdit* replyEdit = dialog->findChild<QTextEdit*>("replyEdit");
        QPushButton* replyButton = dialog->findChild<QPushButton*>("replyButton");
        if (!replyEdit || !replyButton || replyButton->isEnabled())
        {
            dialog->reject();
            return;
        }

        // Empty reply cannot be sent
        replyEdit->setPlainText("   ");
        if (replyButton->isEnabled())
        {
            dialog->reject();
            return;
        }

        replyEdit->setPlainText("I do not agree.");
        isReplyWritten = replyButton->isEnabled();
        replyButton->click();
    }));
    QVERIFY(isReplyWritten);
    QCOMPARE(fixture.modificationCount, 1);

    const std::vector<PDFObjectReference> replies = PDFAnnotationManipulator::getReplies(&fixture.document->getStorage(), page, stroke);
    QCOMPARE(replies.size(), size_t(1));
    QCOMPARE(fixture.contents(replies.front()), QString("I do not agree."));
    QVERIFY(fixture.annotations.isAnnotationSelected(stroke));

    // The popup window displays the reply
    bool isReplyDisplayed = false;
    QVERIFY(SelectionFixture::triggerMenuAction(showMenu, "Show Popup Window", [&isReplyDisplayed](QDialog* dialog)
    {
        for (const QLabel* label : dialog->findChildren<QLabel*>())
        {
            isReplyDisplayed = isReplyDisplayed || label->text() == "I do not agree.";
        }
        dialog->reject();
    }));
    QVERIFY(isReplyDisplayed);
    QCOMPARE(fixture.modificationCount, 1);

    QVERIFY(!fixture.annotations.addAnnotationReply(stroke, QString()));
    QVERIFY(!fixture.annotations.addAnnotationReply(PDFObjectReference(), "Text"));
    QVERIFY(fixture.annotations.addAnnotationReply(replies.front(), "Why?"));
    QCOMPARE(PDFAnnotationManipulator::getReplies(&fixture.document->getStorage(), page, stroke).size(), size_t(2));
}

void AnnotationSelectionTest::doubleClickEditsAnnotation()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(50, 50, 60, 40), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture fixture(builder.build());
    Q_UNUSED(page);

    // The double click opens the editor of the annotation (not the popup window with the replies)
    QString dialogClass;
    bool hasReplyEdit = true;
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, [&]()
    {
        if (QDialog* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget()))
        {
            dialogClass = dialog->metaObject()->className();
            hasReplyEdit = dialog->findChild<QTextEdit*>("replyEdit") != nullptr;
            dialog->reject();
        }
    });
    timer.start(20);

    const QPoint position = fixture.device(QPointF(80, 70));
    QMouseEvent event(QEvent::MouseButtonDblClick, position, fixture.widget.mapToGlobal(position), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    fixture.annotations.mouseDoubleClickEvent(&fixture.widget, &event);
    timer.stop();

    QCOMPARE(dialogClass, QString("pdf::PDFAnnotationPropertiesDialog"));
    QVERIFY(!hasReplyEdit);
    QVERIFY(fixture.annotations.isAnnotationSelected(square));
    QCOMPARE(fixture.modificationCount, 0);
}

void AnnotationSelectionTest::inlineTextFrameFitsItsText()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    PDFFreeTextStyle style;
    style.fontSize = 12.0;
    const PDFObjectReference freeText = builder.createAnnotationFreeText(page, QRectF(50, 100, 200, 100), "Title", QString(), "Short", style, false);

    // Too large frame: it shrinks to the text, its top left corner stays (top = 200)
    QVERIFY(PDFAnnotationManipulator::fitFreeTextRectangleToContents(&builder, freeText));
    const QSizeF oneLine = PDFAnnotationManipulator::getFreeTextSize("Short", style.fontFamily, style.fontSize);
    QRectF rectangle = PDFAnnotationManipulator::getFreeTextRectangle(builder.getStorage(), freeText).normalized();
    QCOMPARE(rectangle.left(), 50.0);
    QCOMPARE(rectangle.bottom(), 200.0);
    QVERIFY(std::abs(rectangle.width() - oneLine.width()) < 0.01);
    QVERIFY(std::abs(rectangle.height() - oneLine.height()) < 0.01);
    QVERIFY(rectangle.height() > style.fontSize && rectangle.height() < 3.0 * style.fontSize);
    QVERIFY(rectangle.width() < 100.0);

    // Already fitted: not modified
    QVERIFY(!PDFAnnotationManipulator::fitFreeTextRectangleToContents(&builder, freeText));

    // Three lines: three times higher (about), still at the same top left corner
    builder.setAnnotationContents(freeText, "Short\nA longer second line\nThird");
    QVERIFY(PDFAnnotationManipulator::fitFreeTextRectangleToContents(&builder, freeText));
    rectangle = PDFAnnotationManipulator::getFreeTextRectangle(builder.getStorage(), freeText).normalized();
    QCOMPARE(rectangle.left(), 50.0);
    QCOMPARE(rectangle.bottom(), 200.0);
    QVERIFY(rectangle.height() > 2.5 * oneLine.height() - 4.0 * PDFAnnotationManipulator::FREE_TEXT_PADDING);
    QVERIFY(rectangle.width() > oneLine.width());

    // A long line is wrapped at the right edge (of the page)
    builder.setAnnotationContents(freeText, "A long line of words, which does not fit between the left side of the box and the edge of the page");
    QVERIFY(PDFAnnotationManipulator::fitFreeTextRectangleToContents(&builder, freeText, 300.0));
    rectangle = PDFAnnotationManipulator::getFreeTextRectangle(builder.getStorage(), freeText).normalized();
    QVERIFY(rectangle.right() <= 300.0 + 0.01);
    QVERIFY(rectangle.height() > 2.0 * oneLine.height() - 2.0 * PDFAnnotationManipulator::FREE_TEXT_PADDING);

    // Only enlarged: a large frame is kept, a small one grows to the text
    QVERIFY(PDFAnnotationManipulator::setFreeTextRectangle(&builder, freeText, QRectF(50, 100, 200, 100)));
    builder.setAnnotationContents(freeText, "Short");
    QVERIFY(!PDFAnnotationManipulator::fitFreeTextRectangleToContents(&builder, freeText, 300.0, true));
    QCOMPARE(PDFAnnotationManipulator::getFreeTextRectangle(builder.getStorage(), freeText).normalized(), QRectF(50, 100, 200, 100));
    QVERIFY(PDFAnnotationManipulator::setFreeTextRectangle(&builder, freeText, QRectF(50, 190, 200, 10)));
    QVERIFY(PDFAnnotationManipulator::fitFreeTextRectangleToContents(&builder, freeText, 300.0, true));
    rectangle = PDFAnnotationManipulator::getFreeTextRectangle(builder.getStorage(), freeText).normalized();
    QCOMPARE(rectangle.width(), 200.0);
    QVERIFY(std::abs(rectangle.height() - oneLine.height()) < 0.01);
    QCOMPARE(rectangle.bottom(), 200.0);
}

void AnnotationSelectionTest::fontOfSelectedInlineTextIsChanged()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    PDFFreeTextStyle style;
    style.fontSize = 12.0;
    style.textColor = Qt::blue;
    const PDFObjectReference freeText = builder.createAnnotationFreeText(page, QRectF(50, 200, 60, 20), "Title", QString(), "Some text", style, false);
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(50, 50, 60, 40), 1.0, Qt::yellow, Qt::black, "Title", QString(), QString());
    SelectionFixture fixture(builder.build());

    // Without a selected inline text, there is no font
    QString fontFamily;
    PDFReal fontSize = 0.0;
    fixture.annotations.setSelectedAnnotations({ square });
    QVERIFY(!fixture.annotations.getSelectedInlineTextFont(&fontFamily, &fontSize));

    fixture.annotations.setSelectedAnnotations({ square, freeText });
    QVERIFY(fixture.annotations.getSelectedInlineTextFont(&fontFamily, &fontSize));
    QCOMPARE(fontFamily, QString("Helvetica"));
    QCOMPARE(fontSize, 12.0);

    // The font is changed, the color is kept, the frame fits the bigger text; the square is not changed
    fixture.annotations.setSelectedAnnotationsFont("DejaVu Sans", 24.0);
    QCOMPARE(fixture.modificationCount, 1);
    QVERIFY(fixture.annotations.getSelectedInlineTextFont(&fontFamily, &fontSize));
    QCOMPARE(fontFamily, QString("DejaVu Sans"));
    QCOMPARE(fontSize, 24.0);

    const PDFDictionary* dictionary = fixture.document->getDictionaryFromObject(fixture.document->getObjectByReference(freeText));
    const PDFAnnotationDefaultAppearance appearance = PDFDocumentBuilder::getDefaultFreeTextAppearance(dictionary);
    QCOMPARE(appearance.getFontColor(), QColor(Qt::blue));

    const QSizeF size = PDFAnnotationManipulator::getFreeTextSize("Some text", "DejaVu Sans", 24.0, 300.0 - 50.0);
    const QRectF rectangle = PDFAnnotationManipulator::getFreeTextRectangle(&fixture.document->getStorage(), freeText).normalized();
    QVERIFY(std::abs(rectangle.height() - size.height()) < 0.01);
    QVERIFY(rectangle.height() > 24.0);
    QCOMPARE(rectangle.left(), 50.0);
    QCOMPARE(rectangle.bottom(), 220.0);
    QCOMPARE(PDFAnnotation::parse(&fixture.document->getStorage(), square)->getRectangle(), QRectF(50, 50, 60, 40));
}

void AnnotationSelectionTest::verticalInlineText()
{
    // inkpage: the letters of a vertical text are stacked (crossword), a letter with its
    // accent is one letter, a space is an empty line
    QCOMPARE(PDFDocumentBuilder::createVerticalFreeText("MOTS"), QString("M\nO\nT\nS"));
    QCOMPARE(PDFDocumentBuilder::createVerticalFreeText("M\nO TS"), QString("M\nO\n \nT\nS"));
    QCOMPARE(PDFDocumentBuilder::createVerticalFreeText(QString::fromUtf8("e\u0301t\u00e9")), QString::fromUtf8("e\u0301\nt\n\u00e9"));
    QCOMPARE(PDFDocumentBuilder::removeVerticalFreeTextBreaks("M\nO\r\nT"), QString("MOT"));

    PDFDocumentBuilder builder;
    builder.appendPage(QRectF(0, 0, 300, 300));
    SelectionFixture fixture(builder.build());
    PDFFreeTextStyle style;
    style.fontSize = 12.0;
    style.vertical = true;

    // The editor stacks the letters while they are typed, centered; the cursor stays after
    // the typed letter
    QVERIFY(fixture.annotations.startNewInlineTextEditing(0, QRectF(50, 200, 20, 20), style));
    QTextEdit* editor = fixture.annotations.getInlineTextEditor();
    QVERIFY(editor);
    QCOMPARE(editor->document()->defaultTextOption().alignment() & Qt::AlignHorizontal_Mask, Qt::Alignment(Qt::AlignHCenter));
    QTest::keyClicks(editor, "MOS");
    QCOMPARE(editor->toPlainText(), QString("M\nO\nS"));
    QTest::keyClick(editor, Qt::Key_Left);
    QTest::keyClicks(editor, "T");
    QCOMPARE(editor->toPlainText(), QString("M\nO\nT\nS"));
    fixture.annotations.finishInlineTextEditing(true);
    QCOMPARE(fixture.modificationCount, 1);

    // The text of the annotation has the line breaks (other readers show it vertical), the
    // private entry marks it as vertical; the box is tall and narrow
    const PDFObjectReference text = fixture.pageAnnotations().back();
    QCOMPARE(fixture.contents(text), QString("M\nO\nT\nS"));
    const PDFAnnotationPtr parsed = PDFAnnotation::parse(&fixture.document->getStorage(), text);
    const PDFFreeTextAnnotation* freeText = dynamic_cast<const PDFFreeTextAnnotation*>(parsed.data());
    QVERIFY(freeText && freeText->isVertical());
    QCOMPARE(freeText->getJustification(), PDFFreeTextAnnotation::Justification::Centered);
    const QRectF rectangle = PDFAnnotationManipulator::getFreeTextRectangle(&fixture.document->getStorage(), text).normalized();
    QVERIFY(rectangle.height() > 2.0 * rectangle.width());

    // A letter added in place is stacked too
    QVERIFY(fixture.annotations.startInlineTextEditing(text, 0));
    QTest::keyClicks(fixture.annotations.getInlineTextEditor(), "!");
    fixture.annotations.finishInlineTextEditing(true);
    QCOMPARE(fixture.contents(text), QString("M\nO\nT\nS\n!"));

    // The annotation window shows the text as one line and stacks it again
    PDFAnnotationProperties properties = PDFAnnotationManipulator::getProperties(&fixture.document->getStorage(), text);
    QVERIFY(properties.vertical);
    QCOMPARE(properties.text, QString("MOTS!"));
    properties.text = "MOT";
    {
        PDFDocumentBuilder modifier(fixture.document.get());
        QVERIFY(PDFAnnotationManipulator::setProperties(&modifier, text, properties));
        QCOMPARE(PDFAnnotation::parse(modifier.getStorage(), text)->getContents(), QString("M\nO\nT"));

        // ...or makes it horizontal
        properties.vertical = false;
        properties.alignment = Qt::AlignLeft;
        QVERIFY(PDFAnnotationManipulator::setProperties(&modifier, text, properties));
        const PDFAnnotationPtr horizontal = PDFAnnotation::parse(modifier.getStorage(), text);
        QCOMPARE(horizontal->getContents(), QString("MOT"));
        QVERIFY(!static_cast<const PDFFreeTextAnnotation*>(horizontal.data())->isVertical());
        QCOMPARE(static_cast<const PDFFreeTextAnnotation*>(horizontal.data())->getJustification(), PDFFreeTextAnnotation::Justification::Left);
    }
}

void AnnotationSelectionTest::newInlineTextIsTypedInPlace()
{
    PDFDocumentBuilder builder;
    builder.appendPage(QRectF(0, 0, 300, 300));
    SelectionFixture fixture(builder.build());

    PDFFreeTextStyle style;
    style.fontSize = 12.0;
    style.textColor = Qt::blue;
    style.backgroundColor = Qt::white;

    // An empty text creates nothing
    QVERIFY(fixture.annotations.startNewInlineTextEditing(0, QRectF(50, 200, 100, 30), style));
    QVERIFY(fixture.annotations.isInlineTextEditing());
    fixture.annotations.finishInlineTextEditing(true);
    QCOMPARE(fixture.modificationCount, 0);

    // The text is typed in the editor, the annotation is created at the validation (one change)
    QVERIFY(fixture.annotations.startNewInlineTextEditing(0, QRectF(50, 200, 100, 30), style));
    QTextEdit* editor = fixture.annotations.getInlineTextEditor();
    QVERIFY(editor);
    QCOMPARE(editor->palette().color(QPalette::Text).rgb(), QColor(Qt::blue).rgb());
    editor->setPlainText("New text");
    fixture.annotations.finishInlineTextEditing(true);
    QCOMPARE(fixture.modificationCount, 1);
    QVERIFY(fixture.annotations.hasSelection());

    const std::vector<PDFObjectReference> annotations = fixture.document->getCatalog()->getPage(0)->getAnnotations();
    QCOMPARE(annotations.size(), size_t(1));
    const PDFObjectReference freeText = annotations.front();
    QCOMPARE(fixture.contents(freeText), QString("New text"));
    QVERIFY(!fixture.numbers(freeText, "IC").empty());
    const PDFDictionary* dictionary = fixture.document->getDictionaryFromObject(fixture.document->getObjectByReference(freeText));
    QCOMPARE(PDFDocumentBuilder::getDefaultFreeTextAppearance(dictionary).getFontColor().rgb(), QColor(Qt::blue).rgb());

    // The text box keeps the drawn rectangle (the text fits into it)
    const QRectF rectangle = PDFAnnotationManipulator::getFreeTextRectangle(&fixture.document->getStorage(), freeText).normalized();
    QVERIFY(SelectionFixture::fuzzyCompare(rectangle, QRectF(50, 200, 100, 30), 0.01));

    // A text larger than the drawn rectangle: the box grows, its top left corner stays
    QVERIFY(fixture.annotations.startNewInlineTextEditing(0, QRectF(50, 100, 20, 15), style));
    fixture.annotations.getInlineTextEditor()->setPlainText("A longer text\nTwo lines");
    fixture.annotations.finishInlineTextEditing(true);
    QCOMPARE(fixture.modificationCount, 2);
    const QSizeF size = PDFAnnotationManipulator::getFreeTextSize("A longer text\nTwo lines", style.fontFamily, style.fontSize);
    const PDFObjectReference grown = fixture.pageAnnotations().back();
    const QRectF grownRectangle = PDFAnnotationManipulator::getFreeTextRectangle(&fixture.document->getStorage(), grown).normalized();
    QVERIFY(qAbs(grownRectangle.left() - 50.0) < 0.01);
    QVERIFY(qAbs(grownRectangle.bottom() - 115.0) < 0.01);
    QVERIFY(qAbs(grownRectangle.width() - size.width()) < 0.01);
    QVERIFY(qAbs(grownRectangle.height() - size.height()) < 0.01);

    // The text is centered vertically in a tall box
    QVERIFY(fixture.annotations.startNewInlineTextEditing(0, QRectF(50, 20, 100, 150), style));
    editor = fixture.annotations.getInlineTextEditor();
    editor->setPlainText("Centered");
    const qreal topMargin = editor->document()->rootFrame()->frameFormat().topMargin();
    const qreal textHeight = editor->document()->size().height() - topMargin;
    QVERIFY(topMargin > 0.0);
    QVERIFY(qAbs(topMargin - (editor->height() - textHeight) / 2.0) <= 1.0);
    fixture.annotations.finishInlineTextEditing(false);

    // Cancelled editing creates nothing
    QVERIFY(fixture.annotations.startNewInlineTextEditing(0, QRectF(50, 100, 100, 30), style));
    fixture.annotations.getInlineTextEditor()->setPlainText("Cancelled");
    fixture.annotations.finishInlineTextEditing(false);
    QCOMPARE(fixture.modificationCount, 2);
}

void AnnotationSelectionTest::doubleClickEditsInlineTextInPlace()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    PDFFreeTextStyle style;
    style.fontSize = 12.0;
    style.textColor = Qt::blue;
    const PDFObjectReference freeText = builder.createAnnotationFreeText(page, QRectF(50, 200, 120, 30), "Title", QString(), "First text", style, false);
    SelectionFixture fixture(builder.build());

    // No dialog is opened (one is rejected and reported, if any)
    QString dialogClass;
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, [&]()
    {
        if (QDialog* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget()))
        {
            dialogClass = dialog->metaObject()->className();
            dialog->reject();
        }
    });
    timer.start(20);

    auto doubleClick = [&fixture](QPointF pagePoint)
    {
        const QPoint position = fixture.device(pagePoint);
        QMouseEvent move(QEvent::MouseMove, position, fixture.widget.mapToGlobal(position), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        fixture.annotations.mouseMoveEvent(&fixture.widget, &move);
        QMouseEvent event(QEvent::MouseButtonDblClick, position, fixture.widget.mapToGlobal(position), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        fixture.annotations.mouseDoubleClickEvent(&fixture.widget, &event);
    };

    doubleClick(QPointF(80, 215));
    QCOMPARE(dialogClass, QString());
    QVERIFY(fixture.annotations.isInlineTextEditing());
    QTextEdit* editor = fixture.annotations.getInlineTextEditor();
    QVERIFY(editor);
    QCOMPARE(editor->toPlainText(), QString("First text"));
    QCOMPARE(editor->palette().color(QPalette::Text), QColor(Qt::blue));
    QVERIFY(fixture.annotations.isAnnotationSelected(freeText));

    // The editor is over the annotation, its font follows the zoom
    const QTransform pageToDevice = fixture.pageToDevice();
    const PDFReal scale = std::sqrt(std::abs(pageToDevice.determinant()));
    QCOMPARE(editor->font().pixelSize(), qRound(12.0 * scale));
    const QRect deviceRectangle = pageToDevice.mapRect(QRectF(50, 200, 120, 30)).toAlignedRect();
    QCOMPARE(editor->geometry().topLeft(), deviceRectangle.topLeft());

    // Unchanged text: the document is not modified
    QTest::keyClick(editor, Qt::Key_Escape);
    QVERIFY(!fixture.annotations.isInlineTextEditing());
    QCOMPARE(fixture.modificationCount, 0);

    // New text on two lines, validated by Esc: one modification, the frame fits the text
    doubleClick(QPointF(80, 215));
    editor = fixture.annotations.getInlineTextEditor();
    QVERIFY(editor);
    editor->setPlainText("New text\nOn two lines, a bit longer");
    QVERIFY(editor->width() > deviceRectangle.width());
    QTest::keyClick(editor, Qt::Key_Escape);
    QVERIFY(!fixture.annotations.isInlineTextEditing());
    QCOMPARE(fixture.modificationCount, 1);
    QCOMPARE(fixture.contents(freeText), QString("New text\nOn two lines, a bit longer"));
    QVERIFY(fixture.annotations.isAnnotationSelected(freeText));

    const QSizeF size = PDFAnnotationManipulator::getFreeTextSize("New text\nOn two lines, a bit longer", style.fontFamily, style.fontSize);
    const QRectF rectangle = PDFAnnotationManipulator::getFreeTextRectangle(&fixture.document->getStorage(), freeText).normalized();
    QCOMPARE(rectangle.left(), 50.0);
    QCOMPARE(rectangle.bottom(), 230.0);
    QVERIFY(std::abs(rectangle.width() - size.width()) < 0.01);
    QVERIFY(std::abs(rectangle.height() - size.height()) < 0.01);

    // A document changed by something else drops the edited text
    doubleClick(QPointF(70, 225));
    QVERIFY(fixture.annotations.isInlineTextEditing());
    fixture.annotations.getInlineTextEditor()->setPlainText("Dropped");
    fixture.apply(PDFModifiedDocument(fixture.document, nullptr, PDFModifiedDocument::Annotation));
    QVERIFY(!fixture.annotations.isInlineTextEditing());
    QCOMPARE(fixture.modificationCount, 1);
    QCOMPARE(fixture.contents(freeText), QString("New text\nOn two lines, a bit longer"));

    // An empty text deletes the inline text
    doubleClick(QPointF(70, 225));
    editor = fixture.annotations.getInlineTextEditor();
    QVERIFY(editor);
    editor->clear();
    QTest::keyClick(editor, Qt::Key_Escape);
    QCOMPARE(fixture.modificationCount, 2);
    QVERIFY(fixture.pageAnnotations().empty());

    timer.stop();
    QCOMPARE(dialogClass, QString());
}

void AnnotationSelectionTest::replyMenuEntryOpensPopup()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    // inkpage: a stroke of the pen (the shapes have no popup window and no reply)
    const PDFObjectReference stroke = builder.createAnnotationInk(page, QPolygonF({ QPointF(50, 70), QPointF(80, 70), QPointF(110, 70) }), 4.0, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ stroke });

    auto showMenu = [&]() { fixture.press(fixture.device(QPointF(80, 70)), Qt::NoModifier, Qt::RightButton); };
    QVERIFY(SelectionFixture::menuActions(showMenu).count("Reply..."));

    // The Reply... entry opens the popup window with the field for the reply
    QVERIFY(SelectionFixture::triggerMenuAction(showMenu, "Reply...", [](QDialog* dialog)
    {
        QTextEdit* replyEdit = dialog->findChild<QTextEdit*>("replyEdit");
        QPushButton* replyButton = dialog->findChild<QPushButton*>("replyButton");
        if (!replyEdit || !replyButton)
        {
            dialog->reject();
            return;
        }

        replyEdit->setPlainText("Agreed.");
        replyButton->click();
    }));
    QCOMPARE(fixture.modificationCount, 1);

    const std::vector<PDFObjectReference> replies = PDFAnnotationManipulator::getReplies(&fixture.document->getStorage(), page, stroke);
    QCOMPARE(replies.size(), size_t(1));
    QCOMPARE(fixture.contents(replies.front()), QString("Agreed."));
}

void AnnotationSelectionTest::pastedTextBecomesInlineText()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(50, 50, 60, 40), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture fixture(builder.build());
    Q_UNUSED(page);

    // Text in the clipboard is pasted as an inline text, its top left corner is at the position
    QApplication::clipboard()->setText("First line\nSecond line\n");
    QVERIFY(!fixture.annotations.canPasteAnnotations());
    QVERIFY(fixture.annotations.canPasteText());
    fixture.annotations.paste(fixture.device(QPointF(100, 250)));
    QCOMPARE(fixture.modificationCount, 1);

    const std::vector<PDFObjectReference> annotations = fixture.pageAnnotations();
    QCOMPARE(annotations.size(), size_t(2));
    const PDFObjectReference freeText = annotations.back();
    QVERIFY(freeText != square);
    QCOMPARE(fixture.contents(freeText), QString("First line\nSecond line"));
    QVERIFY(fixture.annotations.isAnnotationSelected(freeText));

    const PDFAnnotationPtr parsedAnnotation = PDFAnnotation::parse(&fixture.document->getStorage(), freeText);
    QCOMPARE(parsedAnnotation->getType(), AnnotationType::FreeText);
    const QRectF rectangle = parsedAnnotation->getRectangle().normalized();
    QVERIFY(std::abs(rectangle.left() - 100.0) < 0.5);
    QVERIFY(std::abs(rectangle.bottom() - 250.0) < 0.5);
    QVERIFY(rectangle.height() > 10.0);
    QVERIFY(rectangle.right() <= 300.0);

    // Copied annotations are pasted as annotations, not as a text
    fixture.annotations.setSelectedAnnotations({ square });
    fixture.annotations.copySelectedAnnotations();
    QVERIFY(fixture.annotations.canPasteAnnotations());
    QVERIFY(!fixture.annotations.canPasteText());

    // Empty text is not pasted
    QApplication::clipboard()->setText("  \n ");
    QVERIFY(!fixture.annotations.canPaste());
}

void AnnotationSelectionTest::imageAnnotationKeepsItsAppearance()
{
    // Fitting of the image into the rectangle dragged by the user (top of the rectangle, centered)
    const QRectF fitted = PDFCreateImageTool::fitImageIntoRectangle(QSizeF(200, 100), QRectF(10, 10, 100, 100));
    QCOMPARE(fitted, QRectF(10, 60, 100, 50));

    QImage image(40, 20, QImage::Format_RGB32);
    image.fill(Qt::red);

    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference stamp = builder.createAnnotationImage(page, QRectF(50, 50, 80, 40), image, "Title", QString(), "image.png");
    QVERIFY(stamp.isValid());
    SelectionFixture fixture(builder.build());

    const PDFAnnotationPtr parsedAnnotation = PDFAnnotation::parse(&fixture.document->getStorage(), stamp);
    QCOMPARE(parsedAnnotation->getType(), AnnotationType::Stamp);
    QCOMPARE(fixture.entry(stamp, "Name").getString(), QByteArray(PDFDocumentBuilder::IMAGE_STAMP_NAME));
    const PDFObject appearance = fixture.entry(stamp, "AP");
    QVERIFY(!appearance.isNull());

    // The appearance is a form, which draws an image
    const PDFObjectStorage& storage = fixture.document->getStorage();
    const PDFDictionary* appearanceDictionary = storage.getDictionaryFromObject(appearance);
    QVERIFY(appearanceDictionary);
    const PDFDictionary* formDictionary = storage.getDictionaryFromObject(appearanceDictionary->get("N"));
    QVERIFY(formDictionary);
    const PDFDictionary* resources = storage.getDictionaryFromObject(formDictionary->get("Resources"));
    QVERIFY(resources);
    const PDFDictionary* xobjects = storage.getDictionaryFromObject(resources->get("XObject"));
    QVERIFY(xobjects);
    bool hasImage = false;
    for (size_t i = 0; i < xobjects->getCount(); ++i)
    {
        const PDFDictionary* xobject = storage.getDictionaryFromObject(xobjects->getValue(i));
        const PDFObject& subtype = xobject ? storage.getObject(xobject->get("Subtype")) : PDFObject();
        hasImage = hasImage || (subtype.isName() && subtype.getString() == "Image");
    }
    QVERIFY(hasImage);

    // A new color must not replace the image by a generated appearance
    fixture.annotations.setSelectedAnnotations({ stamp });
    fixture.annotations.setSelectedAnnotationsColor(Qt::blue);
    QCOMPARE(fixture.modificationCount, 1);
    QCOMPARE(fixture.entry(stamp, "AP"), appearance);
}

void AnnotationSelectionTest::highlighterCreatesTranslucentInk()
{
    // A black square below a part of the stroke
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 200, 200));
    builder.createAnnotationSquare(page, QRectF(20, 80, 60, 40), 0.0, Qt::black, Qt::black, "Title", QString(), QString());
    SelectionFixture fixture(builder.build());
    QObject::connect(&fixture.tools, &PDFToolManager::documentModified, &fixture.tools, [&fixture](const PDFModifiedDocument& modified)
    {
        fixture.document = modified;
        fixture.apply(PDFModifiedDocument(fixture.document, nullptr, modified.getFlags()));
    });

    QAction action;
    action.setCheckable(true);
    PDFCreateFreehandCurveTool tool(fixture.widget.getDrawWidgetProxy(), &fixture.tools, &action, nullptr, PDFCreateFreehandCurveTool::Type::Highlighter);
    tool.setDocument(PDFModifiedDocument(fixture.document, nullptr));
    tool.setActive(true);

    // The tool is not owned by the tool manager, it gets the modified document here (as in the application)
    QObject::connect(&fixture.tools, &PDFToolManager::documentModified, &tool, [&fixture, &tool](const PDFModifiedDocument& modified)
    {
        tool.setDocument(PDFModifiedDocument(fixture.document, nullptr, modified.getFlags()));
    });

    // Yellow, medium width of the highlighter (the predefined medium width multiplied by its scale)
    QCOMPARE(tool.getStrokeColor(), QColor(255, 255, 0));
    QCOMPARE(tool.getPenWidth(), 2.0 * PDFCreateFreehandCurveTool::HIGHLIGHTER_PEN_WIDTH_SCALE);

    auto drawStroke = [&](PDFReal y)
    {
        const QPoint start = fixture.device(QPointF(10, y));
        QMouseEvent press(QEvent::MouseButtonPress, start, fixture.widget.mapToGlobal(start), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        tool.mousePressEvent(&fixture.widget, &press);
        for (int x = 20; x < 150; x += 10)
        {
            const QPoint point = fixture.device(QPointF(x, y));
            QMouseEvent move(QEvent::MouseMove, point, fixture.widget.mapToGlobal(point), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            tool.mouseMoveEvent(&fixture.widget, &move);
        }
        const QPoint end = fixture.device(QPointF(150, y));
        QMouseEvent release(QEvent::MouseButtonRelease, end, fixture.widget.mapToGlobal(end), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        tool.mouseReleaseEvent(&fixture.widget, &release);
    };

    drawStroke(100);
    QCOMPARE(fixture.pageAnnotations().size(), size_t(2));

    // Translucent ink annotation, multiply blend mode
    const PDFObjectReference ink = fixture.pageAnnotations().back();
    const PDFAnnotationPtr parsedAnnotation = PDFAnnotation::parse(&fixture.document->getStorage(), ink);
    QCOMPARE(parsedAnnotation->getType(), AnnotationType::Ink);
    QCOMPARE(parsedAnnotation->getStrokeOpacity(), PDFCreateFreehandCurveTool::HIGHLIGHTER_OPACITY);
    QCOMPARE(parsedAnnotation->getBlendMode(), BlendMode::Multiply);
    QVERIFY(!fixture.entry(ink, "AP").isNull());

    // The highlighter stays active, the next stroke creates another annotation
    QVERIFY(tool.isActive());
    drawStroke(160);
    QCOMPARE(fixture.pageAnnotations().size(), size_t(3));

    // Rendered: light yellow on the white page, the black square stays black
    QImage image(200, 200, QImage::Format_RGB32);
    image.fill(Qt::white);
    {
        PDFCMSManager cms(nullptr);
        PDFFontCache fontCache(32, 32);
        PDFOptionalContentActivity activity(fixture.document.data(), OCUsage::View, nullptr);
        const PDFModifiedDocument modified(fixture.document.data(), &activity);
        fontCache.setDocument(modified);
        PDFAnnotationManager renderer(&fontCache, nullptr, &cms, &activity, PDFMeshQualitySettings(), PDFRenderer::getDefaultFeatures(), PDFAnnotationManager::Target::View, nullptr);
        renderer.setDocument(modified);

        QPainter painter(&image);
        PDFTextLayoutGetter getter(nullptr, 0);
        QList<PDFRenderError> errors;
        const QTransform transform = PDFRenderer::createPagePointToDevicePointMatrix(fixture.document->getCatalog()->getPage(0), QRectF(0, 0, 200, 200));
        renderer.drawPage(&painter, 0, nullptr, getter, transform, PDFColorConvertor(), errors);
        QVERIFY(errors.isEmpty());
    }

    // Page y = 100 is the image row 100 (the page is 200 points high)
    const QColor onWhite = image.pixelColor(120, 100);
    QVERIFY2(onWhite.red() > 240 && onWhite.green() > 240 && onWhite.blue() > 100 && onWhite.blue() < 160, qPrintable(onWhite.name()));
    const QColor onBlack = image.pixelColor(50, 100);
    QVERIFY2(onBlack.red() < 20 && onBlack.green() < 20 && onBlack.blue() < 20, qPrintable(onBlack.name()));
    QCOMPARE(image.pixelColor(120, 140), QColor(Qt::white));

    tool.setActive(false);
}

void AnnotationSelectionTest::pastedImageBecomesImageAnnotation()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    SelectionFixture fixture(builder.build());
    Q_UNUSED(page);

    // 96 DPI image of 192 x 96 pixels = 144 x 72 points; the image is preferred to the text
    QImage image(192, 96, QImage::Format_RGB32);
    image.fill(Qt::green);
    image.setDotsPerMeterX(qRound(96.0 / 0.0254));
    image.setDotsPerMeterY(qRound(96.0 / 0.0254));
    QMimeData* mimeData = new QMimeData();
    mimeData->setImageData(image);
    mimeData->setText("Some text");
    QApplication::clipboard()->setMimeData(mimeData);

    QVERIFY(fixture.annotations.canPasteImage());
    fixture.annotations.paste(fixture.device(QPointF(50, 250)));
    QCOMPARE(fixture.modificationCount, 1);

    const std::vector<PDFObjectReference> annotations = fixture.pageAnnotations();
    QCOMPARE(annotations.size(), size_t(1));
    QVERIFY(fixture.annotations.isAnnotationSelected(annotations.front()));
    QCOMPARE(fixture.entry(annotations.front(), "Name").getString(), QByteArray(PDFDocumentBuilder::IMAGE_STAMP_NAME));

    const QRectF rectangle = PDFAnnotation::parse(&fixture.document->getStorage(), annotations.front())->getRectangle().normalized();
    QVERIFY(std::abs(rectangle.left() - 50.0) < 0.5);
    QVERIFY(std::abs(rectangle.bottom() - 250.0) < 0.5);
    QVERIFY(std::abs(rectangle.width() - 144.0) < 0.5);
    QVERIFY(std::abs(rectangle.height() - 72.0) < 0.5);

    // A large image is reduced to fit the page (proportions kept)
    QImage largeImage(2000, 1000, QImage::Format_RGB32);
    largeImage.fill(Qt::blue);
    QApplication::clipboard()->setImage(largeImage);
    fixture.annotations.paste(std::nullopt);
    QCOMPARE(fixture.modificationCount, 2);
    const QRectF largeRectangle = PDFAnnotation::parse(&fixture.document->getStorage(), fixture.pageAnnotations().back())->getRectangle().normalized();
    QVERIFY(largeRectangle.width() <= 300.0 - 72.0 + 0.5);
    QVERIFY(std::abs(largeRectangle.width() / largeRectangle.height() - 2.0) < 0.01);
}

void AnnotationSelectionTest::inkIsDrawnAsSmoothCurve()
{
    // The curve goes through every point of the stroke
    const QPolygonF stroke({ QPointF(10, 10), QPointF(20, 30), QPointF(40, 35), QPointF(60, 20), QPointF(70, 50) });
    const QPainterPath path = PDFInkAnnotation::createSmoothPath(stroke);
    QCOMPARE(path.elementCount(), 1 + 3 * (int(stroke.size()) - 1));
    QCOMPARE(QPointF(path.elementAt(0)), stroke.front());
    for (int i = 1; i < stroke.size(); ++i)
    {
        const QPainterPath::Element end = path.elementAt(3 * i);
        QCOMPARE(QPointF(end), stroke[i]);
    }

    // Points on a line give the line, the curve does not bulge between them
    const QPainterPath straight = PDFInkAnnotation::createSmoothPath(QPolygonF({ QPointF(10, 100), QPointF(50, 100), QPointF(90, 100), QPointF(130, 100) }));
    QVERIFY(straight.boundingRect().height() < 1e-9);
    QCOMPARE(straight.boundingRect().width(), 120.0);

    // Two points: a line, one point: a dot
    QCOMPARE(PDFInkAnnotation::createSmoothPath(QPolygonF({ QPointF(1, 1), QPointF(5, 1) })).elementCount(), 2);
    QVERIFY(!PDFInkAnnotation::createSmoothPath(QPolygonF({ QPointF(1, 1) })).isEmpty());
    QVERIFY(PDFInkAnnotation::createSmoothPath(QPolygonF()).isEmpty());

    // The rendered stroke of an ink annotation is straight: nothing is drawn above it
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 200, 200));
    builder.createAnnotationInk(page, QPolygonF({ QPointF(20, 100), QPointF(100, 100), QPointF(180, 100) }), 2.0, Qt::black, "Title", QString(), QString());
    const PDFDocument document = builder.build();

    QImage image(200, 200, QImage::Format_RGB32);
    image.fill(Qt::white);
    PDFCMSManager cms(nullptr);
    PDFFontCache fontCache(32, 32);
    PDFOptionalContentActivity activity(&document, OCUsage::View, nullptr);
    const PDFModifiedDocument modified(const_cast<PDFDocument*>(&document), &activity);
    fontCache.setDocument(modified);
    PDFAnnotationManager renderer(&fontCache, nullptr, &cms, &activity, PDFMeshQualitySettings(), PDFRenderer::getDefaultFeatures(), PDFAnnotationManager::Target::View, nullptr);
    renderer.setDocument(modified);
    const QTransform pageToDevice = PDFRenderer::createPagePointToDevicePointMatrix(document.getCatalog()->getPage(0), QRectF(0, 0, 200, 200));
    {
        QPainter painter(&image);
        PDFTextLayoutGetter getter(nullptr, 0);
        QList<PDFRenderError> errors;
        renderer.drawPage(&painter, 0, nullptr, getter, pageToDevice, PDFColorConvertor(), errors);
    }

    auto pixel = [&](QPointF pagePoint) { return image.pixelColor(pageToDevice.map(pagePoint).toPoint()); };
    QCOMPARE(pixel(QPointF(60, 100)), QColor(Qt::black));
    QCOMPARE(pixel(QPointF(60, 105)), QColor(Qt::white));
    QCOMPARE(pixel(QPointF(60, 95)), QColor(Qt::white));
}

/// Drives an eraser by the mouse (subpixel positions of the page points)
struct EraserDriver
{
    SelectionFixture& fixture;
    PDFEraserTool& tool;

    void send(QEvent::Type type, QPointF pagePoint)
    {
        const QPointF position = fixture.pageToDevice().map(pagePoint);
        const Qt::MouseButton button = (type == QEvent::MouseMove) ? Qt::NoButton : Qt::LeftButton;
        const Qt::MouseButtons buttons = (type == QEvent::MouseButtonRelease) ? Qt::MouseButtons(Qt::NoButton) : Qt::MouseButtons(Qt::LeftButton);
        QMouseEvent event(type, position, fixture.widget.mapToGlobal(position), button, buttons, Qt::NoModifier);
        switch (type)
        {
            case QEvent::MouseButtonPress:
                tool.mousePressEvent(&fixture.widget, &event);
                break;
            case QEvent::MouseButtonRelease:
                tool.mouseReleaseEvent(&fixture.widget, &event);
                break;
            default:
                tool.mouseMoveEvent(&fixture.widget, &event);
                break;
        }
    }

    /// Drags the eraser along the line, the release is optional
    void drag(QPointF start, QPointF end, bool release = true)
    {
        send(QEvent::MouseButtonPress, start);
        for (int i = 1; i <= 10; ++i)
        {
            send(QEvent::MouseMove, start + (end - start) * (i / 10.0));
        }
        if (release)
        {
            send(QEvent::MouseButtonRelease, end);
        }
    }
};

/// Connects the tool to the fixture: the modified document is applied (as in the application)
static void connectTool(SelectionFixture& fixture, PDFWidgetTool* tool)
{
    QObject::connect(&fixture.tools, &PDFToolManager::documentModified, tool, [&fixture, tool](const PDFModifiedDocument& modified)
    {
        ++fixture.modificationCount;
        fixture.document = modified;
        fixture.apply(PDFModifiedDocument(fixture.document, nullptr, modified.getFlags()));
        tool->setDocument(PDFModifiedDocument(fixture.document, nullptr, modified.getFlags()));
    });
    tool->setDocument(PDFModifiedDocument(fixture.document, nullptr));
    tool->setActive(true);
}

void AnnotationSelectionTest::filledPolylinePreview()
{
    // inkpage: the fill of a filled polyline is shown while it is drawn, not only when it
    // is created
    PDFDocumentBuilder builder;
    builder.appendPage(QRectF(0, 0, 300, 300));
    SelectionFixture fixture(builder.build());

    QAction action;
    action.setCheckable(true);
    PDFCreateLineTypeTool tool(fixture.widget.getDrawWidgetProxy(), &fixture.tools, PDFCreateLineTypeTool::Type::PolyLine, &action, nullptr);
    connectTool(fixture, &tool);
    tool.setActive(true);
    auto restoreStyle = qScopeGuard([&tool]() { tool.setFillColor(QColor()); });

    auto send = [&](QEvent::Type type, QPointF pagePoint)
    {
        const QPointF position = fixture.pageToDevice().map(pagePoint);
        const Qt::MouseButton button = (type == QEvent::MouseMove) ? Qt::NoButton : Qt::LeftButton;
        const Qt::MouseButtons buttons = (type == QEvent::MouseButtonPress) ? Qt::MouseButtons(Qt::LeftButton) : Qt::MouseButtons(Qt::NoButton);
        QMouseEvent event(type, position, fixture.widget.mapToGlobal(position), button, buttons, Qt::NoModifier);
        switch (type)
        {
            case QEvent::MouseButtonPress: tool.mousePressEvent(&fixture.widget, &event); break;
            case QEvent::MouseButtonRelease: tool.mouseReleaseEvent(&fixture.widget, &event); break;
            default: tool.mouseMoveEvent(&fixture.widget, &event); break;
        }
    };
    auto click = [&send](QPointF pagePoint)
    {
        send(QEvent::MouseMove, pagePoint);
        send(QEvent::MouseButtonPress, pagePoint);
        send(QEvent::MouseButtonRelease, pagePoint);
    };

    // The preview is drawn as in the widget (the mouse position is in its coordinates)
    const QTransform pageToDevice = fixture.pageToDevice();
    auto renderTool = [&]()
    {
        QImage image(fixture.widget.getDrawWidget()->getWidget()->size(), QImage::Format_RGB32);
        image.fill(Qt::white);
        QPainter painter(&image);
        PDFTextLayoutGetter getter(nullptr, 0);
        QList<PDFRenderError> errors;
        tool.drawPage(&painter, 0, nullptr, getter, pageToDevice, PDFColorConvertor(), errors);
        return image;
    };
    auto pixel = [&pageToDevice](const QImage& image, QPointF pagePoint) { return image.pixelColor(pageToDevice.map(pagePoint).toPoint()); };

    // Three corners of a square are picked, the mouse is at the fourth one: the inside
    // of the square is filled in the preview (with the transparency of the shapes)
    tool.setFillColor(Qt::green);
    click(QPointF(50, 50));
    click(QPointF(150, 50));
    click(QPointF(150, 150));
    send(QEvent::MouseMove, QPointF(50, 150));
    const QColor inside = pixel(renderTool(), QPointF(100, 100));
    QVERIFY(inside != QColor(Qt::white));
    QVERIFY(inside.green() > inside.red() + 20 && inside.green() > inside.blue() + 20);

    // Without the fill, the inside stays empty
    tool.setFillColor(QColor());
    QCOMPARE(pixel(renderTool(), QPointF(100, 100)).rgb(), QColor(Qt::white).rgb());
}

void AnnotationSelectionTest::filledFreehandCurve()
{
    PDFDocumentBuilder builder;
    builder.appendPage(QRectF(0, 0, 300, 300));
    SelectionFixture fixture(builder.build());

    QAction action;
    action.setCheckable(true);
    PDFCreateFreehandCurveTool tool(fixture.widget.getDrawWidgetProxy(), &fixture.tools, &action, nullptr, PDFCreateFreehandCurveTool::Type::Pen);
    connectTool(fixture, &tool);
    auto restoreStyle = qScopeGuard([&tool]() { tool.setFillColor(QColor()); });

    auto send = [&](QEvent::Type type, QPointF pagePoint)
    {
        const QPointF position = fixture.pageToDevice().map(pagePoint);
        const Qt::MouseButton button = (type == QEvent::MouseMove) ? Qt::NoButton : Qt::LeftButton;
        const Qt::MouseButtons buttons = (type == QEvent::MouseButtonRelease) ? Qt::MouseButtons(Qt::NoButton) : Qt::MouseButtons(Qt::LeftButton);
        QMouseEvent event(type, position, fixture.widget.mapToGlobal(position), button, buttons, Qt::NoModifier);
        switch (type)
        {
            case QEvent::MouseButtonPress: tool.mousePressEvent(&fixture.widget, &event); break;
            case QEvent::MouseButtonRelease: tool.mouseReleaseEvent(&fixture.widget, &event); break;
            default: tool.mouseMoveEvent(&fixture.widget, &event); break;
        }
    };

    // An open curve with three sides of a square, the side x = 50 is missing
    auto drawOpenSquare = [&](bool release)
    {
        const QPolygonF corners({ QPointF(50, 50), QPointF(150, 50), QPointF(150, 150), QPointF(50, 150) });
        send(QEvent::MouseButtonPress, corners.front());
        for (int i = 1; i < corners.size(); ++i)
        {
            for (int j = 1; j <= 20; ++j)
            {
                send(QEvent::MouseMove, QLineF(corners[i - 1], corners[i]).pointAt(j / 20.0));
            }
        }
        if (release)
        {
            send(QEvent::MouseButtonRelease, corners.back());
        }
    };

    const QTransform imageMatrix = PDFRenderer::createPagePointToDevicePointMatrix(fixture.document->getCatalog()->getPage(0), QRectF(0, 0, 300, 300));
    auto pixel = [&imageMatrix](const QImage& image, QPointF pagePoint) { return image.pixelColor(imageMatrix.map(pagePoint).toPoint()); };
    auto renderTool = [&]()
    {
        QImage image(300, 300, QImage::Format_RGB32);
        image.fill(Qt::white);
        QPainter painter(&image);
        PDFTextLayoutGetter getter(nullptr, 0);
        QList<PDFRenderError> errors;
        tool.drawPage(&painter, 0, nullptr, getter, imageMatrix, PDFColorConvertor(), errors);
        return image;
    };
    auto renderAnnotations = [&]()
    {
        QImage image(300, 300, QImage::Format_RGB32);
        image.fill(Qt::white);
        PDFCMSManager cms(nullptr);
        PDFFontCache fontCache(32, 32);
        PDFOptionalContentActivity activity(fixture.document.data(), OCUsage::View, nullptr);
        const PDFModifiedDocument modified(fixture.document, &activity);
        fontCache.setDocument(modified);
        PDFAnnotationManager renderer(&fontCache, nullptr, &cms, &activity, PDFMeshQualitySettings(), PDFRenderer::getDefaultFeatures(), PDFAnnotationManager::Target::View, nullptr);
        renderer.setDocument(modified);
        QPainter painter(&image);
        PDFTextLayoutGetter getter(nullptr, 0);
        QList<PDFRenderError> errors;
        renderer.drawPage(&painter, 0, nullptr, getter, imageMatrix, PDFColorConvertor(), errors);
        return image;
    };

    tool.setPenWidth(4.0);
    tool.setStrokeColor(Qt::blue);

    // Without fill: the curve stays open and empty
    QVERIFY(!tool.isFilled());
    drawOpenSquare(true);
    QCOMPARE(fixture.pageAnnotations().size(), size_t(1));
    QVERIFY(fixture.entry(fixture.pageAnnotations().front(), "IC").isNull());
    QImage image = renderAnnotations();
    QCOMPARE(pixel(image, QPointF(100, 100)), QColor(Qt::white));
    QCOMPARE(pixel(image, QPointF(50, 100)), QColor(Qt::white));
    QCOMPARE(pixel(image, QPointF(150, 100)), QColor(Qt::blue));
    tool.setActive(false);
    fixture.document.reset(new PDFDocument(builder.build()));
    fixture.apply(PDFModifiedDocument(fixture.document, nullptr));
    tool.setDocument(PDFModifiedDocument(fixture.document, nullptr));
    tool.setActive(true);

    // With fill: the preview is closed from the mouse to the start and filled
    tool.setFillColor(Qt::yellow);
    QVERIFY(tool.isFilled());
    drawOpenSquare(false);
    image = renderTool();
    QCOMPARE(pixel(image, QPointF(100, 100)), QColor(Qt::yellow));
    QCOMPARE(pixel(image, QPointF(50, 100)), QColor(Qt::blue));
    send(QEvent::MouseButtonRelease, QPointF(50, 150));

    // The created ink is drawn the same way, its appearance stream too (other viewers)
    QCOMPARE(fixture.pageAnnotations().size(), size_t(1));
    const PDFObjectReference annotation = fixture.pageAnnotations().front();
    const PDFAnnotationPtr parsed = PDFAnnotation::parse(&fixture.document->getStorage(), annotation);
    QCOMPARE(parsed->getType(), AnnotationType::Ink);
    QCOMPARE(static_cast<const PDFInkAnnotation*>(parsed.data())->getInteriorColor(), (std::vector<PDFReal>{ 1.0, 1.0, 0.0 }));
    image = renderAnnotations();
    QCOMPARE(pixel(image, QPointF(100, 100)), QColor(Qt::yellow));
    QCOMPARE(pixel(image, QPointF(50, 100)), QColor(Qt::blue));
    QCOMPARE(pixel(image, QPointF(200, 100)), QColor(Qt::white));

    // It is selected on its area: it has priority over an open curve above it, which is
    // around the point, but not under it
    tool.setFillColor(QColor());
    send(QEvent::MouseButtonPress, QPointF(20, 20));
    for (const QPointF& point : { QPointF(100, 20), QPointF(200, 20), QPointF(200, 100), QPointF(200, 200) })
    {
        send(QEvent::MouseMove, point);
    }
    send(QEvent::MouseButtonRelease, QPointF(20, 200));
    QCOMPARE(fixture.pageAnnotations().size(), size_t(2));
    tool.setActive(false);
    QVERIFY(fixture.click(fixture.device(QPointF(100, 80))));
    QVERIFY(fixture.annotations.isAnnotationSelected(annotation));

    // The eraser removes it whole from its inside

    QAction eraserAction;
    eraserAction.setCheckable(true);
    PDFEraserTool eraser(fixture.widget.getDrawWidgetProxy(), &fixture.tools, &eraserAction, nullptr, PDFEraserTool::Mode::Precise);
    connectTool(fixture, &eraser);
    eraser.setEraserSize(4.0);
    EraserDriver driver{ fixture, eraser };
    driver.drag(QPointF(250, 250), QPointF(260, 260));
    QCOMPARE(fixture.pageAnnotations().size(), size_t(2));
    driver.drag(QPointF(100, 100), QPointF(102, 100));
    QCOMPARE(fixture.pageAnnotations().size(), size_t(1));
    QVERIFY(fixture.pageAnnotations().front() != annotation);

    // The highlighter is never filled
    PDFCreateFreehandCurveTool highlighter(fixture.widget.getDrawWidgetProxy(), &fixture.tools, &action, nullptr, PDFCreateFreehandCurveTool::Type::Highlighter);
    highlighter.setFillColor(Qt::yellow);
    QVERIFY(!highlighter.isFilled());
    highlighter.setFillColor(QColor());
}

/// Drags the vertical space tool from a page point to another one
static void dragVerticalSpace(SelectionFixture& fixture, PDFInsertVerticalSpaceTool& tool, QPointF start, QPointF end, Qt::KeyboardModifiers modifiers = Qt::NoModifier, bool release = true)
{
    auto event = [&](QEvent::Type type, QPointF pagePoint, Qt::MouseButton button, Qt::MouseButtons buttons)
    {
        const QPointF position = fixture.pageToDevice().map(pagePoint);
        return QMouseEvent(type, position, fixture.widget.mapToGlobal(position), button, buttons, modifiers);
    };
    QMouseEvent press = event(QEvent::MouseButtonPress, start, Qt::LeftButton, Qt::LeftButton);
    tool.mousePressEvent(&fixture.widget, &press);
    QMouseEvent move = event(QEvent::MouseMove, end, Qt::NoButton, Qt::LeftButton);
    tool.mouseMoveEvent(&fixture.widget, &move);
    if (release)
    {
        QMouseEvent releaseEvent = event(QEvent::MouseButtonRelease, end, Qt::LeftButton, Qt::NoButton);
        tool.mouseReleaseEvent(&fixture.widget, &releaseEvent);
    }
}

void AnnotationSelectionTest::insertVerticalSpace()
{
    // Page coordinates: the y axis goes up, so down on the screen decreases y
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    auto square = [&](const QRectF& rectangle) { return builder.createAnnotationSquare(page, rectangle, 1.0, QColor(), Qt::red, "Title", QString(), QString()); };
    const PDFObjectReference top = square(QRectF(20, 240, 40, 40));
    const PDFObjectReference crossing = square(QRectF(80, 180, 40, 40));
    const PDFObjectReference below = square(QRectF(20, 120, 40, 40));
    const PDFObjectReference lowest = square(QRectF(80, 60, 40, 40));
    const PDFObjectReference otherLayer = square(QRectF(140, 60, 40, 40));
    const PDFObjectReference locked = square(QRectF(200, 60, 40, 40));
    for (const PDFObjectReference& annotation : { top, crossing, below, lowest, locked })
    {
        builder.setAnnotationNoteLayer(annotation);
    }
    {
        PDFObjectFactory factory;
        factory.beginDictionary();
        factory.beginDictionaryItem("F");
        factory << PDFInteger(4 | 128);
        factory.endDictionaryItem();
        factory.endDictionary();
        builder.mergeTo(locked, factory.takeObject());
    }
    SelectionFixture fixture(builder.build());

    QAction action;
    action.setCheckable(true);
    PDFInsertVerticalSpaceTool tool(fixture.widget.getDrawWidgetProxy(), &fixture.tools, &action, nullptr);
    connectTool(fixture, &tool);

    auto rectangle = [&fixture](PDFObjectReference annotation) { return PDFAnnotation::parse(&fixture.document->getStorage(), annotation)->getRectangle(); };
    auto offset = [&](PDFObjectReference annotation, PDFReal bottom) { return rectangle(annotation).top() - bottom; };
    auto isNear = [](PDFReal value, PDFReal expected) { return std::abs(value - expected) < 0.01; };

    // Drag down by 30 points: only the annotations wholly below the start are moved
    dragVerticalSpace(fixture, tool, QPointF(250, 200), QPointF(250, 170));
    QCOMPARE(fixture.modificationCount, 1);
    QVERIFY(isNear(offset(below, 120), -30));
    QVERIFY(isNear(offset(lowest, 60), -30));
    QVERIFY(isNear(rectangle(below).height(), 40));
    QVERIFY(isNear(offset(top, 240), 0));
    QVERIFY(isNear(offset(crossing, 180), 0));
    QVERIFY(isNear(offset(otherLayer, 60), 0));
    QVERIFY(isNear(offset(locked, 60), 0));
    QVERIFY(tool.isActive());

    // The move stops when the lowest annotation is at the edge of the page
    dragVerticalSpace(fixture, tool, QPointF(250, 200), QPointF(250, 20));
    QVERIFY(isNear(offset(lowest, 60), -60));
    QVERIFY(isNear(offset(below, 120), -60));

    // Nothing is modified at the edge
    const int modificationCount = fixture.modificationCount;
    dragVerticalSpace(fixture, tool, QPointF(250, 200), QPointF(250, 20));
    QCOMPARE(fixture.modificationCount, modificationCount);

    // Drag up: the space is removed
    dragVerticalSpace(fixture, tool, QPointF(250, 130), QPointF(250, 150));
    QVERIFY(isNear(offset(lowest, 60), -40));
    QVERIFY(isNear(offset(below, 120), -40));

    // Ctrl: the annotations above are moved, the move stops at the top edge
    dragVerticalSpace(fixture, tool, QPointF(250, 230), QPointF(250, 280), Qt::ControlModifier);
    QVERIFY(isNear(offset(top, 240), 20));
    QVERIFY(isNear(offset(crossing, 180), 0));
    QVERIFY(isNear(offset(below, 120), -40));

    // The preview draws the annotations moved, the cancelled drag changes nothing
    const int beforeCancel = fixture.modificationCount;
    dragVerticalSpace(fixture, tool, QPointF(250, 170), QPointF(250, 160), Qt::NoModifier, false);
    QVERIFY(tool.isMoving());
    QVERIFY(isNear(tool.getOffset(), 10));
    QCOMPARE(fixture.annotations.getPreviewMovedAnnotations(), (std::set<PDFObjectReference>{ below, lowest }));
    QVERIFY(isNear(fixture.annotations.getPreviewOffset().y(), -10));
    QVERIFY(isNear(fixture.annotations.getPreviewOffset().x(), 0));
    QImage image(300, 300, QImage::Format_RGB32);
    const QTransform imageMatrix = PDFRenderer::createPagePointToDevicePointMatrix(fixture.document->getCatalog()->getPage(0), QRectF(0, 0, 300, 300));
    auto renderLowestEdge = [&](PDFReal y)
    {
        PDFCMSManager cms(nullptr);
        PDFFontCache fontCache(32, 32);
        PDFOptionalContentActivity activity(fixture.document.data(), OCUsage::View, nullptr);
        const PDFModifiedDocument modified(fixture.document, &activity);
        fontCache.setDocument(modified);
        PDFAnnotationManager renderer(&fontCache, nullptr, &cms, &activity, PDFMeshQualitySettings(), PDFRenderer::getDefaultFeatures(), PDFAnnotationManager::Target::View, nullptr);
        renderer.setDocument(modified);
        renderer.setPreviewMovedAnnotations(fixture.annotations.getPreviewMovedAnnotations(), fixture.annotations.getPreviewOffset());

        image.fill(Qt::white);
        QPainter painter(&image);
        PDFTextLayoutGetter getter(nullptr, 0);
        QList<PDFRenderError> errors;
        renderer.drawPage(&painter, 0, nullptr, getter, imageMatrix, PDFColorConvertor(), errors);
        painter.end();
        bool isDrawn = false;
        for (int dy = -1; dy <= 1; ++dy)
        {
            isDrawn = isDrawn || image.pixelColor(imageMatrix.map(QPointF(100, y)).toPoint() + QPoint(0, dy)) != QColor(Qt::white);
        }
        return isDrawn;
    };
    const PDFReal edge = rectangle(lowest).bottom();
    QVERIFY(renderLowestEdge(edge - 10));
    QVERIFY(!renderLowestEdge(edge));
    tool.setActive(false);
    QVERIFY(!tool.isMoving());
    QVERIFY(fixture.annotations.getPreviewMovedAnnotations().empty());
    QVERIFY(renderLowestEdge(edge));
    QVERIFY(!renderLowestEdge(edge - 10));
    QCOMPARE(fixture.modificationCount, beforeCancel);
}

void AnnotationSelectionTest::insertVerticalSpaceOnRotatedPage()
{
    // The page is rotated by 90 degrees clockwise: down on the screen is +x of the page
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    builder.setPageRotation(page, PageRotation::Rotate90);
    const PDFObjectReference left = builder.createAnnotationSquare(page, QRectF(20, 100, 40, 40), 1.0, QColor(), Qt::red, "Title", QString(), QString());
    const PDFObjectReference right = builder.createAnnotationSquare(page, QRectF(200, 100, 40, 40), 1.0, QColor(), Qt::red, "Title", QString(), QString());
    builder.setAnnotationNoteLayer(left);
    builder.setAnnotationNoteLayer(right);
    SelectionFixture fixture(builder.build());

    // The direction is taken from the screen, so the test does not assume it
    const QPointF first = fixture.pageToDevice().map(QPointF(100, 150));
    const QPointF second = fixture.pageToDevice().map(QPointF(130, 150));
    QVERIFY(std::abs(first.x() - second.x()) < 1e-6);
    QVERIFY(second.y() > first.y());

    QAction action;
    action.setCheckable(true);
    PDFInsertVerticalSpaceTool tool(fixture.widget.getDrawWidgetProxy(), &fixture.tools, &action, nullptr);
    connectTool(fixture, &tool);
    dragVerticalSpace(fixture, tool, QPointF(100, 150), QPointF(130, 150));
    auto x = [&fixture](PDFObjectReference annotation) { return PDFAnnotation::parse(&fixture.document->getStorage(), annotation)->getRectangle().left(); };
    QVERIFY(std::abs(x(right) - 230) < 0.01);
    QVERIFY(std::abs(x(left) - 20) < 0.01);
    dragVerticalSpace(fixture, tool, QPointF(100, 150), QPointF(290, 150));
    QVERIFY(std::abs(x(right) - 260) < 0.01);
}

void AnnotationSelectionTest::eraserCutsStrokesOfTheNoteLayer()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference ink = builder.createAnnotationInk(page, QPolygonF({ QPointF(50, 100), QPointF(250, 100) }), 2.0, Qt::black, "Title", QString(), QString());
    const PDFObjectReference otherInk = builder.createAnnotationInk(page, QPolygonF({ QPointF(50, 150), QPointF(250, 150) }), 2.0, Qt::black, "Title", QString(), QString());
    const PDFObjectReference rectangle = builder.createAnnotationPolygon(page, QPolygonF({ QPointF(50, 180), QPointF(250, 180), QPointF(250, 260), QPointF(50, 260) }), 3.0, QColor(), Qt::blue, "Title", QString(), QString());
    const PDFObjectReference ellipse = builder.createAnnotationCircle(page, QRectF(20, 20, 40, 40), 1.0, Qt::yellow, Qt::red, "Title", QString(), QString());
    builder.setAnnotationNoteLayer(ink);
    builder.setAnnotationNoteLayer(rectangle);
    const PDFObjectReference notes = builder.setAnnotationNoteLayer(ellipse);
    SelectionFixture fixture(builder.build());

    QAction action;
    action.setCheckable(true);
    PDFEraserTool tool(fixture.widget.getDrawWidgetProxy(), &fixture.tools, &action, nullptr, PDFEraserTool::Mode::Precise);
    connectTool(fixture, &tool);
    tool.setEraserSize(10.0);
    EraserDriver driver{ fixture, tool };

    auto strokes = [&fixture](PDFObjectReference annotation)
    {
        return PDFAnnotationManipulator::getEraserStrokes(PDFAnnotation::parse(&fixture.document->getStorage(), annotation).data());
    };

    // A vertical drag through the strokes: the document is changed at the release only
    driver.drag(QPointF(150, 80), QPointF(150, 280), false);
    QVERIFY(tool.isErasing());
    QCOMPARE(fixture.modificationCount, 0);
    driver.send(QEvent::MouseButtonRelease, QPointF(150, 280));
    QVERIFY(!tool.isErasing());
    QCOMPARE(fixture.modificationCount, 1);

    // The ink of the note layer is cut at the eraser (radius 5 + half of the width 1)
    PDFAnnotationManipulator::EraserStrokes inkStrokes = strokes(ink);
    QCOMPARE(inkStrokes.strokes.size(), size_t(2));
    QVERIFY(std::abs(inkStrokes.strokes[0].back().x() - 144.0) < 0.01);
    QVERIFY(std::abs(inkStrokes.strokes[1].front().x() - 156.0) < 0.01);

    // The ink, which is not in the note layer, is not erased
    QCOMPARE(strokes(otherInk).strokes.size(), size_t(1));

    // The rectangle is converted to an ink (the same reference, color, width and layer)
    // cut at its top and its bottom side
    const PDFAnnotationPtr converted = PDFAnnotation::parse(&fixture.document->getStorage(), rectangle);
    QCOMPARE(converted->getType(), AnnotationType::Ink);
    QCOMPARE(converted->getOptionalContent(), notes);
    QCOMPARE(converted->getBorder().getWidth(), 3.0);
    QCOMPARE(PDFAnnotation::getDrawColorFromAnnotationColor(converted->getColor(), 1.0), QColor(Qt::blue));
    QCOMPARE(strokes(rectangle).strokes.size(), size_t(2));
    QVERIFY(!fixture.entry(rectangle, "Vertices").isArray());
    QVERIFY(!fixture.entry(rectangle, "AP").isNull());

    // A filled shape is erased whole, even if the eraser touches only its border
    const std::vector<PDFObjectReference> annotationsBefore = fixture.pageAnnotations();
    QVERIFY(std::count(annotationsBefore.cbegin(), annotationsBefore.cend(), ellipse) == 1);
    driver.drag(QPointF(70, 40), QPointF(64, 40));
    QCOMPARE(fixture.modificationCount, 2);
    const std::vector<PDFObjectReference> annotations = fixture.pageAnnotations();
    QVERIFY(std::find(annotations.cbegin(), annotations.cend(), ellipse) == annotations.cend());

    // An ink erased completely is deleted
    driver.drag(QPointF(40, 100), QPointF(260, 100));
    QCOMPARE(fixture.modificationCount, 3);
    const std::vector<PDFObjectReference> remaining = fixture.pageAnnotations();
    QVERIFY(std::find(remaining.cbegin(), remaining.cend(), ink) == remaining.cend());

    // Nothing touched: the document is not modified
    driver.drag(QPointF(280, 20), QPointF(290, 30));
    QCOMPARE(fixture.modificationCount, 3);
}

void AnnotationSelectionTest::strokeEraserRemovesWholeStrokes()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference ink = builder.createAnnotationInk(page, Polygons{ QPolygonF({ QPointF(50, 100), QPointF(250, 100) }), QPolygonF({ QPointF(50, 200), QPointF(250, 200) }) },
                                                               2.0, Qt::black, "Title", QString(), QString());
    const PDFObjectReference line = builder.createAnnotationLine(page, QRectF(), QPointF(50, 250), QPointF(250, 250), 1.0, QColor(), Qt::red, "Title", QString(), QString(), AnnotationLineEnding::None, AnnotationLineEnding::None);
    builder.setAnnotationNoteLayer(ink);
    builder.setAnnotationNoteLayer(line);
    SelectionFixture fixture(builder.build());

    QAction action;
    action.setCheckable(true);
    PDFEraserTool tool(fixture.widget.getDrawWidgetProxy(), &fixture.tools, &action, nullptr, PDFEraserTool::Mode::WholeStroke);
    connectTool(fixture, &tool);
    tool.setEraserSize(10.0);
    EraserDriver driver{ fixture, tool };

    // A click on the first stroke removes it, the second stays whole
    driver.drag(QPointF(120, 103), QPointF(120, 103));
    QCOMPARE(fixture.modificationCount, 1);
    const PDFAnnotationManipulator::EraserStrokes strokes = PDFAnnotationManipulator::getEraserStrokes(PDFAnnotation::parse(&fixture.document->getStorage(), ink).data());
    QCOMPARE(strokes.strokes.size(), size_t(1));
    QCOMPARE(strokes.strokes.front().front(), QPointF(50, 200));
    QCOMPARE(strokes.strokes.front().back(), QPointF(250, 200));

    // The last stroke: the ink is deleted; a touched line is deleted too
    driver.drag(QPointF(200, 195), QPointF(200, 255));
    QCOMPARE(fixture.modificationCount, 2);
    QVERIFY(fixture.pageAnnotations().empty());
}

void AnnotationSelectionTest::strokeEraserRemovesObjectsOfTheLayer()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    PDFFreeTextStyle style;
    const PDFObjectReference text = builder.createAnnotationFreeText(page, QRectF(50, 200, 100, 30), "Title", QString(), "Text", style, false);
    const PDFObjectReference note = builder.createAnnotationText(page, QRectF(200, 200, 20, 20), TextAnnotationIcon::Note, "Title", QString(), "Note", false);
    const PDFObjectReference otherLayerText = builder.createAnnotationFreeText(page, QRectF(50, 100, 100, 30), "Title", QString(), "Other", style, false);
    const PDFObjectReference readOnlyText = builder.createAnnotationFreeText(page, QRectF(200, 100, 60, 30), "Title", QString(), "Read only", style, false);
    builder.setAnnotationNoteLayer(text);
    builder.setAnnotationNoteLayer(note);
    builder.setAnnotationNoteLayer(readOnlyText);
    {
        PDFObjectFactory factory;
        factory.beginDictionary();
        factory.beginDictionaryItem("F");
        factory << PDFInteger(PDFAnnotation::Print | PDFAnnotation::ReadOnly);
        factory.endDictionaryItem();
        factory.endDictionary();
        builder.mergeTo(readOnlyText, factory.takeObject());
    }
    SelectionFixture fixture(builder.build());

    QAction action;
    action.setCheckable(true);
    PDFEraserTool tool(fixture.widget.getDrawWidgetProxy(), &fixture.tools, &action, nullptr, PDFEraserTool::Mode::WholeStroke);
    connectTool(fixture, &tool);
    tool.setEraserSize(10.0);
    EraserDriver driver{ fixture, tool };

    auto has = [&fixture](PDFObjectReference annotation)
    {
        const std::vector<PDFObjectReference> annotations = fixture.pageAnnotations();
        return std::find(annotations.cbegin(), annotations.cend(), annotation) != annotations.cend();
    };

    // A click inside the inline text deletes it whole, the sticky note is erased by a drag over it
    driver.drag(QPointF(100, 215), QPointF(100, 215));
    QCOMPARE(fixture.modificationCount, 1);
    QVERIFY(!has(text));
    QVERIFY(has(note));
    driver.drag(QPointF(190, 210), QPointF(230, 210));
    QCOMPARE(fixture.modificationCount, 2);
    QVERIFY(!has(note));

    // A text outside of the active layer and a read-only text are not erased
    driver.drag(QPointF(100, 115), QPointF(230, 115));
    QCOMPARE(fixture.modificationCount, 2);
    QVERIFY(has(otherLayerText));
    QVERIFY(has(readOnlyText));
}

void AnnotationSelectionTest::eraserIgnoresHiddenNoteLayer()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference ink = builder.createAnnotationInk(page, QPolygonF({ QPointF(50, 100), QPointF(250, 100) }), 2.0, Qt::black, "Title", QString(), QString());
    const PDFObjectReference notes = builder.setAnnotationNoteLayer(ink);
    SelectionFixture fixture(builder.build());

    // The note layer is hidden in the view
    PDFOptionalContentActivity activity(fixture.document.data(), OCUsage::View, nullptr);
    activity.setState(notes, OCState::OFF);
    fixture.apply(PDFModifiedDocument());
    fixture.apply(PDFModifiedDocument(fixture.document, &activity));

    QAction action;
    action.setCheckable(true);
    PDFEraserTool tool(fixture.widget.getDrawWidgetProxy(), &fixture.tools, &action, nullptr, PDFEraserTool::Mode::Precise);
    connectTool(fixture, &tool);
    EraserDriver driver{ fixture, tool };

    driver.drag(QPointF(150, 80), QPointF(150, 120));
    QCOMPARE(fixture.modificationCount, 0);
    QCOMPARE(fixture.pageAnnotations().size(), size_t(1));

    // Shown again: the ink is erased
    activity.setState(notes, OCState::ON);
    driver.drag(QPointF(150, 80), QPointF(150, 120));
    QCOMPARE(fixture.modificationCount, 1);
    fixture.apply(PDFModifiedDocument(fixture.document, nullptr));
}

void AnnotationSelectionTest::penKeepsEveryPreciseMove()
{
    PDFDocumentBuilder builder;
    builder.appendPage(QRectF(0, 0, 200, 200));
    SelectionFixture fixture(builder.build());
    QObject::connect(&fixture.tools, &PDFToolManager::documentModified, &fixture.tools, [&fixture](const PDFModifiedDocument& modified)
    {
        fixture.document = modified;
        fixture.apply(PDFModifiedDocument(fixture.document, nullptr, modified.getFlags()));
    });

    QAction action;
    action.setCheckable(true);
    PDFCreateFreehandCurveTool tool(fixture.widget.getDrawWidgetProxy(), &fixture.tools, &action, nullptr, PDFCreateFreehandCurveTool::Type::Pen);
    tool.setDocument(PDFModifiedDocument(fixture.document, nullptr));
    tool.setActive(true);

    // Mouse events at subpixel positions (as the pen of a tablet gives them)
    const QTransform pageToDevice = fixture.pageToDevice();
    auto send = [&](QEvent::Type type, QPointF pagePoint)
    {
        const QPointF position = pageToDevice.map(pagePoint);
        const Qt::MouseButton button = (type == QEvent::MouseMove) ? Qt::NoButton : Qt::LeftButton;
        const Qt::MouseButtons buttons = (type == QEvent::MouseButtonRelease) ? Qt::MouseButtons(Qt::NoButton) : Qt::MouseButtons(Qt::LeftButton);
        QMouseEvent event(type, position, fixture.widget.mapToGlobal(position), button, buttons, Qt::NoModifier);
        switch (type)
        {
            case QEvent::MouseButtonPress:
                tool.mousePressEvent(&fixture.widget, &event);
                break;
            case QEvent::MouseButtonRelease:
                tool.mouseReleaseEvent(&fixture.widget, &event);
                break;
            default:
                tool.mouseMoveEvent(&fixture.widget, &event);
                break;
        }
    };

    QCoreApplication::setAttribute(Qt::AA_CompressHighFrequencyEvents, true);
    send(QEvent::MouseButtonPress, QPointF(20.05, 100.05));

    // The mouse moves are not compressed while the stroke is drawn
    QVERIFY(!QCoreApplication::testAttribute(Qt::AA_CompressHighFrequencyEvents));

    // Moves of 0.1 pt: only the ones at least 0.3 pt from the previous kept point are added
    for (int i = 1; i <= 10; ++i)
    {
        send(QEvent::MouseMove, QPointF(20.05 + 0.1 * i, 100.05));
    }
    std::vector<QPointF> points = tool.getPickedPoints();
    QVERIFY(points.size() >= 3 && points.size() <= 5);
    for (size_t i = 1; i < points.size(); ++i)
    {
        QVERIFY(QLineF(points[i - 1], points[i]).length() >= PDFCreateFreehandCurveTool::MINIMAL_POINT_DISTANCE - 1e-9);
    }

    // The points are not rounded to the pixels of the widget
    QVERIFY(std::abs(points.front().x() - 20.05) < 1e-6);
    QVERIFY(std::abs(points.front().y() - 100.05) < 1e-6);

    for (int x = 30; x < 150; x += 10)
    {
        send(QEvent::MouseMove, QPointF(x, 100.05 + (x - 30) / 4.0));
    }
    send(QEvent::MouseButtonRelease, QPointF(150, 130));
    QVERIFY(QCoreApplication::testAttribute(Qt::AA_CompressHighFrequencyEvents));

    // The pen stays active for the next stroke
    QVERIFY(tool.isActive());

    // An ink annotation, its appearance is made of curves with round ends
    const std::vector<PDFObjectReference> annotations = fixture.pageAnnotations();
    QCOMPARE(annotations.size(), size_t(1));
    const PDFAnnotationPtr annotation = PDFAnnotation::parse(&fixture.document->getStorage(), annotations.front());
    QCOMPARE(annotation->getType(), AnnotationType::Ink);

    const PDFDictionary* appearance = fixture.document->getDictionaryFromObject(fixture.entry(annotations.front(), "AP"));
    QVERIFY(appearance);
    const PDFObject normalAppearance = fixture.document->getObject(appearance->get("N"));
    QVERIFY(normalAppearance.isStream());
    const QByteArray content = fixture.document->getDecodedStream(normalAppearance.getStream());
    QVERIFY2(content.contains(" c\n") || content.contains(" c "), content.constData());
    QVERIFY2(content.contains("1 J"), content.constData());
    QVERIFY2(content.contains("1 j"), content.constData());
}

void AnnotationSelectionTest::annotationIsHiddenWithItsLayer()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 200, 200));
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(50, 50, 100, 100), 0.0, Qt::black, Qt::black, "Title", QString(), QString());
    QVERIFY(!builder.findOptionalContentGroup("Notes").isValid());

    // The first layer creates the optional content properties, the second one is added to them
    const PDFObjectReference notes = builder.createOptionalContentGroup("Notes");
    const PDFObjectReference answers = builder.createOptionalContentGroup("Answers", false, false);
    QCOMPARE(builder.findOptionalContentGroup("Notes"), notes);
    QCOMPARE(builder.findOptionalContentGroup("Answers"), answers);
    QVERIFY(!builder.findOptionalContentGroup("Background").isValid());
    builder.setAnnotationOptionalContent(square, notes);

    const PDFDocument document = builder.build();
    const PDFOptionalContentProperties* properties = document.getCatalog()->getOptionalContentProperties();
    QVERIFY(properties->isValid());
    QCOMPARE(properties->getAllOptionalContentGroups(), (std::vector<PDFObjectReference>{ notes, answers }));
    QCOMPARE(properties->getOptionalContentGroup(notes).getName(), QString("Notes"));
    QCOMPARE(properties->getOptionalContentGroup(answers).getName(), QString("Answers"));

    // Shown in the layer list (Order), hidden layer not shown and not printed
    const PDFObject& order = document.getObject(properties->getDefaultConfiguration().getOrder());
    QVERIFY(order.isArray());
    QCOMPARE(order.getArray()->getCount(), size_t(2));
    PDFOptionalContentActivity viewActivity(&document, OCUsage::View, nullptr);
    QCOMPARE(viewActivity.getState(notes), OCState::ON);
    QCOMPARE(viewActivity.getState(answers), OCState::OFF);
    PDFOptionalContentActivity printActivity(&document, OCUsage::Print, nullptr);
    QCOMPARE(printActivity.getState(notes), OCState::ON);
    QCOMPARE(printActivity.getState(answers), OCState::OFF);

    const PDFAnnotationPtr annotation = PDFAnnotation::parse(&document.getStorage(), square);
    QCOMPARE(annotation->getOptionalContent(), notes);

    // The black square is drawn only when its layer is shown
    auto render = [&document](PDFOptionalContentActivity* activity)
    {
        QImage image(200, 200, QImage::Format_RGB32);
        image.fill(Qt::white);
        PDFCMSManager cms(nullptr);
        PDFFontCache fontCache(32, 32);
        const PDFModifiedDocument modified(const_cast<PDFDocument*>(&document), activity);
        fontCache.setDocument(modified);
        PDFAnnotationManager renderer(&fontCache, nullptr, &cms, activity, PDFMeshQualitySettings(), PDFRenderer::getDefaultFeatures(), PDFAnnotationManager::Target::View, nullptr);
        renderer.setDocument(modified);

        QPainter painter(&image);
        PDFTextLayoutGetter getter(nullptr, 0);
        QList<PDFRenderError> errors;
        const QTransform transform = PDFRenderer::createPagePointToDevicePointMatrix(document.getCatalog()->getPage(0), QRectF(0, 0, 200, 200));
        renderer.drawPage(&painter, 0, nullptr, getter, transform, PDFColorConvertor(), errors);
        return image.pixelColor(100, 100);
    };
    QCOMPARE(render(&viewActivity), QColor(Qt::black));
    viewActivity.setState(notes, OCState::OFF);
    QCOMPARE(render(&viewActivity), QColor(Qt::white));

    // Removed from its layer: always shown
    builder.setAnnotationOptionalContent(square, PDFObjectReference());
    const PDFDocument documentWithoutLayer = builder.build();
    QVERIFY(!PDFAnnotation::parse(&documentWithoutLayer.getStorage(), square)->getOptionalContent().isValid());
}

void AnnotationSelectionTest::drawingToolsPutTheirAnnotationsInTheNoteLayer()
{
    PDFDocumentBuilder builder;
    builder.appendPage(QRectF(0, 0, 300, 300));
    SelectionFixture fixture(builder.build());
    QVERIFY(!fixture.document->getCatalog()->getOptionalContentProperties()->isValid());
    QObject::connect(&fixture.tools, &PDFToolManager::documentModified, &fixture.tools, [&fixture](const PDFModifiedDocument& modified)
    {
        fixture.document = modified;
        fixture.apply(PDFModifiedDocument(fixture.document, nullptr, modified.getFlags()));
    });

    // The tools are not owned by the tool manager, they get the modified document here (as in the application)
    auto useTool = [&fixture](PDFWidgetTool* tool, const std::function<void()>& draw)
    {
        tool->setDocument(PDFModifiedDocument(fixture.document, nullptr));
        QMetaObject::Connection connection = QObject::connect(&fixture.tools, &PDFToolManager::documentModified, tool, [&fixture, tool](const PDFModifiedDocument& modified)
        {
            tool->setDocument(PDFModifiedDocument(fixture.document, nullptr, modified.getFlags()));
        });
        tool->setActive(true);
        draw();
        tool->setActive(false);
        QObject::disconnect(connection);
    };

    // A move is done with the left button held during a drag, without it before a click
    auto mouse = [&fixture](PDFWidgetTool* tool, QEvent::Type type, QPointF pagePoint, bool leftButtonHeld = false)
    {
        const QPoint point = fixture.device(pagePoint);
        const Qt::MouseButton button = (type == QEvent::MouseMove) ? Qt::NoButton : Qt::LeftButton;
        const Qt::MouseButtons buttons = (type == QEvent::MouseButtonPress || leftButtonHeld) ? Qt::MouseButtons(Qt::LeftButton) : Qt::MouseButtons(Qt::NoButton);
        QMouseEvent event(type, point, fixture.widget.mapToGlobal(point), button, buttons, Qt::NoModifier);
        switch (type)
        {
            case QEvent::MouseButtonPress:
                tool->mousePressEvent(&fixture.widget, &event);
                break;
            case QEvent::MouseButtonRelease:
                tool->mouseReleaseEvent(&fixture.widget, &event);
                break;
            default:
                tool->mouseMoveEvent(&fixture.widget, &event);
                break;
        }
    };

    // Two clicks: a line from the first point to the second one, or a rectangle
    auto clickTwice = [&mouse](PDFWidgetTool* tool, QPointF first, QPointF second)
    {
        for (const QPointF& point : { first, second })
        {
            mouse(tool, QEvent::MouseMove, point);
            mouse(tool, QEvent::MouseButtonPress, point);
            mouse(tool, QEvent::MouseButtonRelease, point);
        }
    };

    auto drag = [&mouse](PDFWidgetTool* tool, PDFReal y)
    {
        mouse(tool, QEvent::MouseButtonPress, QPointF(20, y));
        for (int x = 30; x < 150; x += 10)
        {
            mouse(tool, QEvent::MouseMove, QPointF(x, y), true);
        }
        mouse(tool, QEvent::MouseButtonRelease, QPointF(150, y));
    };

    QAction action;
    action.setCheckable(true);
    PDFCreateLineTypeTool lineTool(fixture.widget.getDrawWidgetProxy(), &fixture.tools, PDFCreateLineTypeTool::Type::Line, &action, nullptr);
    useTool(&lineTool, [&]() { clickTwice(&lineTool, QPointF(20, 20), QPointF(120, 40)); });
    QCOMPARE(fixture.pageAnnotations().size(), size_t(1));

    PDFCreateLineTypeTool rectangleTool(fixture.widget.getDrawWidgetProxy(), &fixture.tools, PDFCreateLineTypeTool::Type::Rectangle, &action, nullptr);
    useTool(&rectangleTool, [&]() { clickTwice(&rectangleTool, QPointF(20, 60), QPointF(120, 100)); });
    QCOMPARE(fixture.pageAnnotations().size(), size_t(2));

    PDFCreateEllipseTool ellipseTool(fixture.widget.getDrawWidgetProxy(), &fixture.tools, &action, nullptr);
    useTool(&ellipseTool, [&]() { clickTwice(&ellipseTool, QPointF(150, 60), QPointF(250, 100)); });
    QCOMPARE(fixture.pageAnnotations().size(), size_t(3));

    PDFCreateFreehandCurveTool freehandTool(fixture.widget.getDrawWidgetProxy(), &fixture.tools, &action, nullptr, PDFCreateFreehandCurveTool::Type::Pen);
    useTool(&freehandTool, [&]() { drag(&freehandTool, 150); });
    QCOMPARE(fixture.pageAnnotations().size(), size_t(4));

    PDFCreateFreehandCurveTool highlighterTool(fixture.widget.getDrawWidgetProxy(), &fixture.tools, &action, nullptr, PDFCreateFreehandCurveTool::Type::Highlighter);
    useTool(&highlighterTool, [&]() { drag(&highlighterTool, 200); });
    QCOMPARE(fixture.pageAnnotations().size(), size_t(5));

    // The arrows are lines with open arrows at their end, or at both ends
    PDFCreateLineTypeTool arrowTool(fixture.widget.getDrawWidgetProxy(), &fixture.tools, PDFCreateLineTypeTool::Type::Arrow, &action, nullptr);
    useTool(&arrowTool, [&]() { clickTwice(&arrowTool, QPointF(20, 230), QPointF(120, 250)); });
    QCOMPARE(fixture.pageAnnotations().size(), size_t(6));

    PDFCreateLineTypeTool doubleArrowTool(fixture.widget.getDrawWidgetProxy(), &fixture.tools, PDFCreateLineTypeTool::Type::DoubleArrow, &action, nullptr);
    useTool(&doubleArrowTool, [&]() { clickTwice(&doubleArrowTool, QPointF(150, 230), QPointF(250, 250)); });
    QCOMPARE(fixture.pageAnnotations().size(), size_t(7));

    std::vector<std::pair<AnnotationLineEnding, AnnotationLineEnding>> lineEndings;
    for (const PDFObjectReference& reference : fixture.pageAnnotations())
    {
        const PDFAnnotationPtr annotation = PDFAnnotation::parse(&fixture.document->getStorage(), reference);
        if (const PDFLineAnnotation* line = dynamic_cast<const PDFLineAnnotation*>(annotation.data()))
        {
            lineEndings.emplace_back(line->getStartLineEnding(), line->getEndLineEnding());
        }
    }
    QCOMPARE(lineEndings.size(), size_t(3));
    QVERIFY(lineEndings[0] == std::make_pair(AnnotationLineEnding::None, AnnotationLineEnding::None));
    QVERIFY(lineEndings[1] == std::make_pair(AnnotationLineEnding::None, AnnotationLineEnding::OpenArrow));
    QVERIFY(lineEndings[2] == std::make_pair(AnnotationLineEnding::OpenArrow, AnnotationLineEnding::OpenArrow));

    // Pasted text becomes an inline text
    QApplication::clipboard()->setText("Pasted text");
    fixture.annotations.paste(fixture.device(QPointF(20, 280)));
    QCOMPARE(fixture.pageAnnotations().size(), size_t(8));

    // One "Notes" layer, created by the first annotation, holds every annotation
    const PDFOptionalContentProperties* properties = fixture.document->getCatalog()->getOptionalContentProperties();
    QVERIFY(properties->isValid());
    QCOMPARE(properties->getAllOptionalContentGroups().size(), size_t(1));
    const PDFObjectReference notes = properties->getAllOptionalContentGroups().front();
    QCOMPARE(properties->getOptionalContentGroup(notes).getName(), QString(PDFDocumentBuilder::NOTE_LAYER_NAME));

    for (const PDFObjectReference& reference : fixture.pageAnnotations())
    {
        const PDFAnnotationPtr annotation = PDFAnnotation::parse(&fixture.document->getStorage(), reference);
        QCOMPARE(annotation->getOptionalContent(), notes);
    }
}

void AnnotationSelectionTest::layersAreRenamedPrintedMovedAndRemoved()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 200, 200));
    const PDFObjectReference notes = builder.createOptionalContentGroup("Notes");
    const PDFObjectReference answers = builder.createOptionalContentGroup("Answers");
    const PDFObjectReference drafts = builder.createOptionalContentGroup("Drafts");

    // A new layer is at the top of the list
    QCOMPARE(builder.getOptionalContentGroupsInOrder(), (std::vector<PDFObjectReference>{ drafts, answers, notes }));

    auto square = [&](PDFObjectReference layer)
    {
        const PDFObjectReference annotation = builder.createAnnotationSquare(page, QRectF(10, 10, 20, 20), 1.0, Qt::black, Qt::black, "Title", QString(), QString());
        if (layer.isValid())
        {
            builder.setAnnotationOptionalContent(annotation, layer);
        }
        return annotation;
    };
    const PDFObjectReference inNotes = square(notes);
    const PDFObjectReference inDrafts = square(drafts);
    const PDFObjectReference withoutLayer = square(PDFObjectReference());
    const PDFObjectReference inAnswers = square(answers);
    QCOMPARE(builder.getOptionalContentGroupAnnotations(notes), (std::vector<std::pair<PDFObjectReference, PDFObjectReference>>{ { page, inNotes } }));

    auto annotations = [&builder, page]()
    {
        const PDFDocument document = builder.build();
        return document.getCatalog()->getPage(0)->getAnnotations();
    };
    Q_UNUSED(page);

    // The annotations are drawn in the order of the layers (the top layer last), the
    // annotation without a layer keeps its place
    builder.reorderAnnotationsByLayers();
    QCOMPARE(annotations(), (std::vector<PDFObjectReference>{ inNotes, inAnswers, withoutLayer, inDrafts }));

    // The bottom layer is moved to the top: its annotation is drawn last
    QVERIFY(builder.moveOptionalContentGroup(notes, -2));
    QCOMPARE(builder.getOptionalContentGroupsInOrder(), (std::vector<PDFObjectReference>{ notes, drafts, answers }));
    QCOMPARE(annotations(), (std::vector<PDFObjectReference>{ inAnswers, inDrafts, withoutLayer, inNotes }));
    QVERIFY(!builder.moveOptionalContentGroup(notes, -1));
    QVERIFY(!builder.moveOptionalContentGroup(answers, 1));
    QVERIFY(builder.moveOptionalContentGroup(answers, -1));
    QCOMPARE(builder.getOptionalContentGroupsInOrder(), (std::vector<PDFObjectReference>{ notes, answers, drafts }));

    // Renamed, not printed (shown in the view)
    builder.setOptionalContentGroupName(answers, "Solutions");
    QVERIFY(builder.isOptionalContentGroupPrinted(answers));
    builder.setOptionalContentGroupPrinted(answers, false);
    QVERIFY(!builder.isOptionalContentGroupPrinted(answers));
    {
        const PDFDocument document = builder.build();
        const PDFOptionalContentProperties* properties = document.getCatalog()->getOptionalContentProperties();
        QCOMPARE(properties->getOptionalContentGroup(answers).getName(), QString("Solutions"));
        PDFOptionalContentActivity printActivity(&document, OCUsage::Print, nullptr);
        QCOMPARE(printActivity.getState(answers), OCState::OFF);
        QCOMPARE(printActivity.getState(notes), OCState::ON);
        PDFOptionalContentActivity viewActivity(&document, OCUsage::View, nullptr);
        QCOMPARE(viewActivity.getState(answers), OCState::ON);
    }
    builder.setOptionalContentGroupPrinted(answers, true);
    QVERIFY(builder.isOptionalContentGroupPrinted(answers));

    // Removed from the list and from the configuration, the other layers stay
    builder.removeOptionalContentGroup(drafts);
    QCOMPARE(builder.getOptionalContentGroupsInOrder(), (std::vector<PDFObjectReference>{ notes, answers }));
    const PDFDocument document = builder.build();
    const PDFOptionalContentProperties* properties = document.getCatalog()->getOptionalContentProperties();
    QVERIFY(properties->isValid());
    QVERIFY(!properties->hasOptionalContentGroup(drafts));
    for (const PDFOptionalContentConfiguration::UsageApplication& usage : properties->getDefaultConfiguration().getUsageApplications())
    {
        QVERIFY(std::find(usage.optionalContentGroups.cbegin(), usage.optionalContentGroups.cend(), drafts) == usage.optionalContentGroups.cend());
    }
    QCOMPARE(properties->findOptionalContentGroup("Solutions"), answers);
}

void AnnotationSelectionTest::activeLayerGetsTheNewAnnotations()
{
    PDFDocumentBuilder builder;
    builder.appendPage(QRectF(0, 0, 200, 200));
    const PDFObjectReference notes = builder.createOptionalContentGroup("Notes");
    const PDFObjectReference answers = builder.createOptionalContentGroup("Answers");
    SelectionFixture fixture(builder.build());

    // Without a choice, the active layer is the note layer
    PDFOptionalContentActivity activity(fixture.document.data(), OCUsage::View, nullptr);
    QCOMPARE(activity.getActiveLayer(), notes);
    QSignalSpy activeLayerChanged(&activity, &PDFOptionalContentActivity::activeLayerChanged);
    activity.setActiveLayer(answers);
    QCOMPARE(activity.getActiveLayer(), answers);
    QCOMPARE(activeLayerChanged.count(), 1);

    fixture.apply(PDFModifiedDocument());
    fixture.apply(PDFModifiedDocument(fixture.document, &activity));
    QCOMPARE(fixture.widget.getDrawWidgetProxy()->getActiveLayer(), answers);

    // The pen draws in the active layer
    QAction action;
    action.setCheckable(true);
    PDFCreateFreehandCurveTool tool(fixture.widget.getDrawWidgetProxy(), &fixture.tools, &action, nullptr, PDFCreateFreehandCurveTool::Type::Pen);
    QObject::connect(&fixture.tools, &PDFToolManager::documentModified, &tool, [&](const PDFModifiedDocument& modified)
    {
        fixture.document = modified;
        activity.setDocument(fixture.document.data());
        fixture.apply(PDFModifiedDocument(fixture.document, &activity, modified.getFlags()));
        tool.setDocument(PDFModifiedDocument(fixture.document, &activity, modified.getFlags()));
    });
    tool.setDocument(PDFModifiedDocument(fixture.document, &activity));
    tool.setActive(true);

    auto drawStroke = [&](PDFReal y)
    {
        const QPoint start = fixture.device(QPointF(20, y));
        QMouseEvent press(QEvent::MouseButtonPress, start, fixture.widget.mapToGlobal(start), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        tool.mousePressEvent(&fixture.widget, &press);
        for (int x = 30; x <= 120; x += 10)
        {
            const QPoint point = fixture.device(QPointF(x, y));
            QMouseEvent move(QEvent::MouseMove, point, fixture.widget.mapToGlobal(point), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            tool.mouseMoveEvent(&fixture.widget, &move);
        }
        const QPoint end = fixture.device(QPointF(130, y));
        QMouseEvent release(QEvent::MouseButtonRelease, end, fixture.widget.mapToGlobal(end), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        tool.mouseReleaseEvent(&fixture.widget, &release);
    };

    drawStroke(100);
    QCOMPARE(fixture.pageAnnotations().size(), size_t(1));
    QCOMPARE(PDFAnnotation::parse(&fixture.document->getStorage(), fixture.pageAnnotations().back())->getOptionalContent(), answers);

    // The active layer does not exist any more (another document): the note layer is used
    activity.setActiveLayer(PDFObjectReference(9999, 0));
    QCOMPARE(activity.getActiveLayer(), notes);
    drawStroke(150);
    QCOMPARE(PDFAnnotation::parse(&fixture.document->getStorage(), fixture.pageAnnotations().back())->getOptionalContent(), notes);

    tool.setActive(false);
    fixture.apply(PDFModifiedDocument());
}

void AnnotationSelectionTest::layerModelShowsTheLayersOfAnOpenedFile_data()
{
    QTest::addColumn<QByteArray>("properties");
    QTest::addColumn<QStringList>("layers");

    // The layers of a file written by another application: with the order of the
    // layers, without it (the order is optional), with a group name, with an entry
    // which is not a layer of the document
    QTest::newRow("order") << QByteArray("<< /OCGs [4 0 R 5 0 R] /D << /Order [5 0 R 4 0 R] >> >>") << QStringList({ "Second", "First" });
    QTest::newRow("without order") << QByteArray("<< /OCGs [4 0 R 5 0 R] /D << >> >>") << QStringList({ "First", "Second" });
    QTest::newRow("group") << QByteArray("<< /OCGs [4 0 R 5 0 R] /D << /Order [(Group) 4 0 R 5 0 R] >> >>") << QStringList({ "First", "Second" });
    QTest::newRow("unknown entry") << QByteArray("<< /OCGs [4 0 R 5 0 R] /D << /Order [4 0 R 9 0 R 5 0 R] >> >>") << QStringList({ "First", "Second" });
    QTest::newRow("missing layer in order") << QByteArray("<< /OCGs [4 0 R 5 0 R] /D << /Order [4 0 R] >> >>") << QStringList({ "First", "Second" });
}

void AnnotationSelectionTest::layerModelShowsTheLayersOfAnOpenedFile()
{
    QFETCH(QByteArray, properties);
    QFETCH(QStringList, layers);

    // A small file with two layers, written by hand
    const std::vector<QByteArray> objects = {
        "<< /Type /Catalog /Pages 2 0 R /OCProperties " + properties + " >>",
        "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
        "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 200] >>",
        "<< /Type /OCG /Name (First) >>",
        "<< /Type /OCG /Name (Second) >>",
    };
    QByteArray buffer = "%PDF-1.7\n";
    std::vector<int> offsets;
    for (size_t i = 0; i < objects.size(); ++i)
    {
        offsets.push_back(buffer.size());
        buffer += QByteArray::number(int(i + 1)) + " 0 obj\n" + objects[i] + "\nendobj\n";
    }
    const int xrefOffset = buffer.size();
    buffer += "xref\n0 " + QByteArray::number(int(objects.size() + 1)) + "\n0000000000 65535 f \n";
    for (const int offset : offsets)
    {
        buffer += QByteArray::number(offset).rightJustified(10, '0') + " 00000 n \n";
    }
    buffer += "trailer\n<< /Size " + QByteArray::number(int(objects.size() + 1)) + " /Root 1 0 R >>\nstartxref\n" + QByteArray::number(xrefOffset) + "\n%%EOF\n";

    PDFDocumentReader reader(nullptr, [](bool* ok) { *ok = false; return QString(); }, true, false);
    PDFDocument document = reader.readFromBuffer(buffer);
    QCOMPARE(reader.getReadingResult(), PDFDocumentReader::Result::OK);
    QVERIFY(document.getCatalog()->getOptionalContentProperties()->isValid());
    PDFOptionalContentActivity activity(&document, OCUsage::View, nullptr);

    PDFOptionalContentTreeItemModel model(nullptr);
    model.setDocument(PDFModifiedDocument(&document, &activity));
    model.setActivity(&activity);
    QVERIFY(!model.isEmpty());

    // The layers are listed (in a group, if there is one)
    QModelIndex parent;
    if (model.rowCount(parent) == 1 && !model.getLayer(model.index(0, 0, parent)).isValid())
    {
        parent = model.index(0, 0, parent);
    }
    QStringList names;
    for (int row = 0; row < model.rowCount(parent); ++row)
    {
        names << model.index(row, PDFOptionalContentTreeItemModel::NameColumn, parent).data(Qt::DisplayRole).toString();
    }
    QCOMPARE(names, layers);
}

void AnnotationSelectionTest::layerModelShowsTheLayersOfASavedFile()
{
    // The layers created in inkpage are shown again, when the saved file is opened
    PDFDocumentBuilder builder;
    builder.appendPage(QRectF(0, 0, 200, 200));
    builder.createOptionalContentGroup("Notes");
    builder.createOptionalContentGroup("Answers");
    const PDFDocument document = builder.build();

    QBuffer buffer;
    QVERIFY(buffer.open(QBuffer::WriteOnly));
    PDFDocumentWriter writer(nullptr);
    QVERIFY(writer.write(&buffer, &document));
    buffer.close();

    PDFDocumentReader reader(nullptr, [](bool* ok) { *ok = false; return QString(); }, true, false);
    PDFDocument readDocument = reader.readFromBuffer(buffer.data());
    QCOMPARE(reader.getReadingResult(), PDFDocumentReader::Result::OK);
    PDFOptionalContentActivity activity(&readDocument, OCUsage::View, nullptr);

    PDFOptionalContentTreeItemModel model(nullptr);
    model.setDocument(PDFModifiedDocument(&readDocument, &activity));
    model.setActivity(&activity);
    QCOMPARE(model.rowCount(QModelIndex()), 2);
    QCOMPARE(model.index(0, PDFOptionalContentTreeItemModel::NameColumn, QModelIndex()).data(Qt::DisplayRole).toString(), QString("Answers"));
    QCOMPARE(model.index(1, PDFOptionalContentTreeItemModel::NameColumn, QModelIndex()).data(Qt::DisplayRole).toString(), QString("Notes"));
}

void AnnotationSelectionTest::layerModelShowsTheLayers()
{
    PDFDocumentBuilder builder;
    builder.appendPage(QRectF(0, 0, 200, 200));
    const PDFObjectReference notes = builder.createOptionalContentGroup("Notes");
    const PDFObjectReference answers = builder.createOptionalContentGroup("Answers", true, false);
    const PDFDocument document = builder.build();
    PDFOptionalContentActivity activity(&document, OCUsage::View, nullptr);

    QImage image(16, 16, QImage::Format_ARGB32);
    image.fill(Qt::red);
    const QIcon icon(QPixmap::fromImage(image));

    PDFOptionalContentTreeItemModel model(nullptr);
    model.setIcons(icon, icon);
    model.setEditable(true);
    model.setDocument(PDFModifiedDocument(const_cast<PDFDocument*>(&document), &activity));
    model.setActivity(&activity);

    // Columns: eye, printer, name; the top layer first
    QCOMPARE(model.columnCount(QModelIndex()), 3);
    QCOMPARE(model.rowCount(QModelIndex()), 2);
    QCOMPARE(model.getLayer(model.index(0, 0, QModelIndex())), answers);
    QCOMPARE(model.getIndex(notes).row(), 1);
    QCOMPARE(model.getIndex(notes).column(), int(PDFOptionalContentTreeItemModel::NameColumn));
    QCOMPARE(model.getIndex(notes, PDFOptionalContentTreeItemModel::VisibleColumn).data(Qt::DisplayRole), QVariant());
    QCOMPARE(model.getIndex(notes).data(Qt::DisplayRole).toString(), QString("Notes"));

    // The active layer is bold
    QVERIFY(model.getIndex(notes).data(Qt::FontRole).value<QFont>().bold());
    QVERIFY(!model.getIndex(answers).data(Qt::FontRole).isValid());
    activity.setActiveLayer(answers);
    QVERIFY(model.getIndex(answers).data(Qt::FontRole).value<QFont>().bold());

    // Shown and printed
    QVERIFY(model.isLayerVisible(answers));
    QVERIFY(!model.isLayerPrinted(answers));
    QVERIFY(model.isLayerPrinted(notes));
    QCOMPARE(model.getIndex(answers, PDFOptionalContentTreeItemModel::PrintColumn).data(Qt::AccessibleTextRole).toString(), QString("Not printed"));
    activity.setState(answers, OCState::OFF);
    QVERIFY(!model.isLayerVisible(answers));
    QCOMPARE(model.getIndex(answers, PDFOptionalContentTreeItemModel::VisibleColumn).data(Qt::AccessibleTextRole).toString(), QString("Hidden"));
    QVERIFY(!model.getIndex(answers, PDFOptionalContentTreeItemModel::VisibleColumn).data(Qt::DecorationRole).isNull());

    // The name is edited in the name column only; the document is changed by the receiver of the signal
    QVERIFY(model.flags(model.getIndex(notes)).testFlag(Qt::ItemIsEditable));
    QVERIFY(!model.flags(model.getIndex(notes, PDFOptionalContentTreeItemModel::VisibleColumn)).testFlag(Qt::ItemIsEditable));
    QSignalSpy renamed(&model, &PDFOptionalContentTreeItemModel::layerRenamed);
    QVERIFY(model.setData(model.getIndex(notes), "Homework", Qt::EditRole));
    QCOMPARE(renamed.count(), 1);
    QCOMPARE(renamed.front().at(1).toString(), QString("Homework"));
    QVERIFY(!model.setData(model.getIndex(notes), "  ", Qt::EditRole));
}

void AnnotationSelectionTest::layerStatesFollowTheModifiedDocument()
{
    PDFDocumentBuilder builder;
    builder.appendPage(QRectF(0, 0, 200, 200));
    const PDFObjectReference notes = builder.createOptionalContentGroup("Notes");
    PDFDocument first = builder.build();

    PDFOptionalContentActivity activity(&first, OCUsage::View, nullptr);
    QCOMPARE(activity.getState(notes), OCState::ON);
    activity.setState(notes, OCState::OFF);

    // A layer added by a modification gets its default state, the user's choice is kept for the others
    const PDFObjectReference answers = builder.createOptionalContentGroup("Answers", false, false);
    const PDFObjectReference extra = builder.createOptionalContentGroup("Extra");
    PDFDocument second = builder.build();
    activity.setDocument(&second);
    QCOMPARE(activity.getState(notes), OCState::OFF);
    QCOMPARE(activity.getState(answers), OCState::OFF);
    QCOMPARE(activity.getState(extra), OCState::ON);

    // The new layer can be switched (unknown layers are ignored by setState)
    activity.setState(answers, OCState::ON);
    QCOMPARE(activity.getState(answers), OCState::ON);

    // Back to the first document (undo): the removed layers are forgotten
    activity.setDocument(&first);
    QCOMPARE(activity.getState(notes), OCState::OFF);
    QCOMPARE(activity.getState(answers), OCState::Unknown);
}

void AnnotationSelectionTest::colorOfInlineTextChangesItsText()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    PDFFreeTextStyle style;
    style.fontFamily = "Courier";
    style.fontSize = 14.0;
    style.textColor = Qt::black;
    const PDFObjectReference freeText = builder.createAnnotationFreeText(page, QRectF(50, 50, 150, 40), "Title", QString(), "Some text", style, false);
    SelectionFixture fixture(builder.build());

    // The color of the selected inline text is the color of its text, the font is kept
    fixture.annotations.setSelectedAnnotations({ freeText });
    fixture.annotations.setSelectedAnnotationsColor(Qt::red);
    QCOMPARE(fixture.modificationCount, 1);

    const PDFDictionary* dictionary = fixture.document->getDictionaryFromObject(fixture.document->getObjectByReference(freeText));
    const PDFAnnotationDefaultAppearance appearance = PDFDocumentBuilder::getDefaultFreeTextAppearance(dictionary);
    QCOMPARE(appearance.getFontColor().rgb(), QColor(Qt::red).rgb());
    QCOMPARE(appearance.getFontSize(), 14.0);
    QCOMPARE(PDFDocumentBuilder::decodeFreeTextFontName(appearance.getFontName()), QString("Courier"));
    QCOMPARE(fixture.contents(freeText), QString("Some text"));
}

void AnnotationSelectionTest::attachedFileIsReplaced()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference fileSpecification = builder.createFileSpecification("old.txt");
    const PDFObjectReference attachment = builder.createAnnotationFileAttachment(page, QPointF(100, 100), fileSpecification, FileAttachmentIcon::Paperclip, "Title", "Description");
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(200, 200, 60, 40), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture fixture(builder.build());

    fixture.annotations.setSelectedAnnotations({ attachment });
    const QRectF rectangle = fixture.rectangle(attachment);
    std::map<QString, bool> actions = SelectionFixture::menuActions([&]() { fixture.press(fixture.device(rectangle.center()), Qt::NoModifier, Qt::RightButton); });
    QVERIFY(actions.count("Replace Attached File..."));

    fixture.annotations.setSelectedAnnotations({ square });
    actions = SelectionFixture::menuActions([&]() { fixture.press(fixture.device(QPointF(230, 220)), Qt::NoModifier, Qt::RightButton); });
    QVERIFY(!actions.count("Replace Attached File..."));

    const QByteArray data = "Content of the new file";
    QVERIFY(fixture.annotations.setAnnotationFileAttachment(attachment, "new.txt", data));
    QVERIFY(!fixture.annotations.setAnnotationFileAttachment(square, "new.txt", data));
    QVERIFY(!fixture.annotations.setAnnotationFileAttachment(PDFObjectReference(), "new.txt", data));
    QCOMPARE(fixture.modificationCount, 1);

    const PDFAnnotationPtr parsed = PDFAnnotation::parse(&fixture.document->getStorage(), attachment);
    const PDFFileAttachmentAnnotation* fileAttachment = dynamic_cast<const PDFFileAttachmentAnnotation*>(parsed.data());
    QVERIFY(fileAttachment);
    QCOMPARE(fileAttachment->getFileSpecification().getPlatformFileName(), QString("new.txt"));
    const PDFEmbeddedFile* embeddedFile = fileAttachment->getFileSpecification().getPlatformFile();
    QVERIFY(embeddedFile && embeddedFile->isValid());
    QCOMPARE(fixture.document->getDecodedStream(embeddedFile->getStream()), data);
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(attachment), rectangle, 0.01));
}

void AnnotationSelectionTest::selectionIsDrawn()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference polygon = builder.createAnnotationPolygon(page, { QPointF(50, 50), QPointF(150, 50), QPointF(100, 150) }, 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    const PDFObjectReference note = builder.createAnnotationText(page, QRectF(200, 200, 20, 20), TextAnnotationIcon::Note, "Title", "Subject", "Contents", false);
    const PDFObjectReference callout = builder.createAnnotationFreeText(page, QRectF(160, 10, 130, 140), QRectF(200, 100, 80, 30), "Title", "Subject", "Contents",
                                                                        Qt::AlignLeft, QPointF(170, 20), QPointF(200, 110), AnnotationLineEnding::OpenArrow, AnnotationLineEnding::None);
    const PDFObjectReference highlight = builder.createAnnotationHighlight(page, QRectF(50, 250, 100, 12), Qt::yellow);
    SelectionFixture fixture(builder.build());

    // Returns the number of pixels drawn by the markers of the selection
    auto countDrawnPixels = [&fixture]()
    {
        QImage image(800, 800, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        {
            QPainter painter(&image);
            fixture.annotations.drawPostRendering(&painter, image.rect());
        }

        int count = 0;
        for (int y = 0; y < image.height(); ++y)
        {
            for (int x = 0; x < image.width(); ++x)
            {
                count += qAlpha(image.pixel(x, y)) > 0 ? 1 : 0;
            }
        }
        return count;
    };

    QCOMPARE(countDrawnPixels(), 0);

    // Selected annotations with the frame and the handles, points of the polygon
    fixture.annotations.setSelectedAnnotations({ polygon });
    const int polygonPixels = countDrawnPixels();
    QVERIFY(polygonPixels > 0);

    // Dragged point - preview of the shape and the numeric feedback
    QVERIFY(fixture.press(fixture.device(QPointF(100, 150))));
    QVERIFY(fixture.move(fixture.device(QPointF(120, 180))));
    QVERIFY(countDrawnPixels() != polygonPixels);
    QVERIFY(fixture.key(Qt::Key_Escape));
    QCOMPARE(fixture.modificationCount, 0);

    // Dragged handle - the annotation is drawn, as it will look like
    const QRectF frame = fixture.pageToDevice().mapRect(fixture.rectangle(polygon)).normalized();
    // (there is no vertex of the polygon at the top left corner of the frame)
    QVERIFY(fixture.press(frame.topLeft().toPoint()));
    QVERIFY(fixture.move(frame.topLeft().toPoint() - QPoint(40, 30)));
    QVERIFY(countDrawnPixels() > polygonPixels);
    QVERIFY(fixture.key(Qt::Key_Escape));

    // Point edited from the keyboard
    QVERIFY(fixture.key(Qt::Key_Right, Qt::AltModifier));
    QVERIFY(countDrawnPixels() > polygonPixels);

    // Group of annotations, a sticky note without handles, text box of a callout, marked line
    fixture.annotations.setSelectedAnnotations({ polygon, note, callout, highlight });
    QVERIFY(countDrawnPixels() > 0);
    fixture.annotations.setSelectedAnnotations({ note });
    QVERIFY(countDrawnPixels() > 0);
    fixture.annotations.setSelectedAnnotations({ highlight });
    QVERIFY(countDrawnPixels() > 0);

    fixture.annotations.setSelectedAnnotations({ callout });
    const QRectF textFrame = fixture.pageToDevice().mapRect(QRectF(200, 100, 80, 30)).normalized();
    QVERIFY(fixture.press(textFrame.topRight().toPoint()));
    QVERIFY(fixture.move(textFrame.topRight().toPoint() + QPoint(10, -10)));
    QVERIFY(countDrawnPixels() > 0);
    QVERIFY(fixture.key(Qt::Key_Escape));

    // Rubber band and the annotation under the cursor
    fixture.annotations.clearSelection();
    QVERIFY(fixture.press(fixture.device(QPointF(20, 280)), Qt::ControlModifier));
    QVERIFY(fixture.move(fixture.device(QPointF(160, 20)), Qt::ControlModifier));
    QVERIFY(countDrawnPixels() > 0);
    QVERIFY(fixture.release(fixture.device(QPointF(160, 20)), Qt::ControlModifier));
    QVERIFY(fixture.annotations.isAnnotationSelected(polygon));

    fixture.annotations.clearSelection();
    fixture.move(fixture.device(QPointF(210, 210)), Qt::NoModifier, Qt::NoButton);
    QVERIFY(countDrawnPixels() > 0);
    QCOMPARE(fixture.modificationCount, 0);
}

void AnnotationSelectionTest::reviewPointDragNoRotate_data()
{
    QTest::addColumn<int>("rotation");
    QTest::newRow("unrotated-control") << 0;
    QTest::newRow("rotate-90") << 90;
    QTest::newRow("rotate-180") << 180;
    QTest::newRow("rotate-270") << 270;
}

void AnnotationSelectionTest::reviewPointDragNoRotate()
{
    QFETCH(int, rotation);
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const QPolygonF points = { QPointF(60, 100), QPointF(140, 100), QPointF(100, 160) };
    const PDFObjectReference polygon = builder.createAnnotationPolygon(page, points, 1.0, Qt::yellow, Qt::black, "Title", "Subject", "");
    SelectionFixture::setEntry(builder, page, "Rotate", PDFObject::createInteger(rotation));
    SelectionFixture::setEntry(builder, polygon, "F", PDFObject::createInteger(PDFAnnotation::NoRotate));
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({polygon});

    auto displayedPoints = [&]()
    {
        const PDFAnnotationPtr annotation = PDFAnnotation::parse(&fixture.document->getStorage(), polygon);
        QRectF rectangle = annotation->getRectangle();
        const QTransform matrix = fixture.annotations.prepareTransformations(fixture.pageToDevice(), &fixture.widget,
            annotation->getEffectiveFlags(), fixture.document->getCatalog()->getPage(0), rectangle);
        QPolygonF result;
        for (const QPointF& point : PDFAnnotationManipulator::getEditablePoints(annotation.data()).points)
        {
            result << matrix.map(point);
        }
        return result;
    };

    const QPolygonF before = displayedPoints();
    // Moving the top vertex changes the annotation anchor. The other vertices must stay put.
    const QPoint target = before[2].toPoint() + QPoint(30, -20);
    QVERIFY(fixture.press(before[2].toPoint()));
    QVERIFY(fixture.move(target, Qt::ControlModifier));
    QVERIFY(fixture.release(target, Qt::ControlModifier));
    QCOMPARE(fixture.modificationCount, 1);
    const QPolygonF after = displayedPoints();
    qInfo() << "Displayed points before/after:" << before << after << "target:" << target;
    const bool followsCursor = QLineF(after[2], QPointF(target)).length() < 2.0;
    const bool otherPointsStayPut = QLineF(after[0], before[0]).length() < 2.0 && QLineF(after[1], before[1]).length() < 2.0;
    QVERIFY(followsCursor && otherPointsStayPut);
}

void AnnotationSelectionTest::editsOfNoRotateAnnotation_data()
{
    QTest::addColumn<int>("rotation");
    QTest::addColumn<int>("flags");
    QTest::newRow("no-rotate-90") << 90 << int(PDFAnnotation::NoRotate);
    QTest::newRow("no-rotate-180") << 180 << int(PDFAnnotation::NoRotate);
    QTest::newRow("no-zoom-90") << 90 << int(PDFAnnotation::NoZoom);
    QTest::newRow("no-rotate-no-zoom-270") << 270 << int(PDFAnnotation::NoRotate | PDFAnnotation::NoZoom);
}

void AnnotationSelectionTest::editsOfNoRotateAnnotation()
{
    QFETCH(int, rotation);
    QFETCH(int, flags);

    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const QPolygonF points = { QPointF(60, 100), QPointF(140, 100), QPointF(140, 140), QPointF(100, 160) };
    const PDFObjectReference polygon = builder.createAnnotationPolygon(page, points, 1.0, Qt::yellow, Qt::black, "Title", "Subject", "");
    SelectionFixture::setEntry(builder, page, "Rotate", PDFObject::createInteger(rotation));
    SelectionFixture::setEntry(builder, polygon, "F", PDFObject::createInteger(flags));
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ polygon });

    auto displayedPoints = [&]()
    {
        const PDFAnnotationPtr annotation = PDFAnnotation::parse(&fixture.document->getStorage(), polygon);
        QRectF rectangle = annotation->getRectangle();
        const QTransform matrix = fixture.annotations.prepareTransformations(fixture.pageToDevice(), &fixture.widget,
            annotation->getEffectiveFlags(), fixture.document->getCatalog()->getPage(0), rectangle);
        QPolygonF result;
        for (const QPointF& point : PDFAnnotationManipulator::getEditablePoints(annotation.data()).points)
        {
            result << matrix.map(point);
        }
        return result;
    };

    auto isNear = [](const QPointF& left, const QPointF& right) { return QLineF(left, right).length() < 0.5; };

    // The top vertex (it defines the anchor of the displayed annotation) is moved by the
    // keyboard. It moves in the direction of the arrow on the screen, other vertices stay.
    const QPolygonF before = displayedPoints();
    QVERIFY(fixture.key(Qt::Key_Left, Qt::AltModifier));
    QCOMPARE(fixture.annotations.getActivePoint(), 3);

    for (const auto& [key, direction] : { std::pair<Qt::Key, QPointF>{ Qt::Key_Up, QPointF(0, -1) }, std::pair<Qt::Key, QPointF>{ Qt::Key_Left, QPointF(-1, 0) },
                                          std::pair<Qt::Key, QPointF>{ Qt::Key_Down, QPointF(0, 1) }, std::pair<Qt::Key, QPointF>{ Qt::Key_Right, QPointF(1, 0) } })
    {
        const QPolygonF start = displayedPoints();
        QVERIFY(fixture.key(key, Qt::ShiftModifier));
        const QPolygonF moved = displayedPoints();
        const QPointF difference = moved[3] - start[3];
        const qreal distance = QLineF(moved[3], start[3]).length();
        QVERIFY(distance > 2.0);
        QVERIFY(isNear(difference / distance, direction));
        QVERIFY(isNear(moved[0], before[0]) && isNear(moved[1], before[1]) && isNear(moved[2], before[2]));
    }
    QVERIFY(isNear(displayedPoints()[3], before[3]));

    // The vertex is removed
    QVERIFY(fixture.key(Qt::Key_Delete));
    const QPolygonF after = displayedPoints();
    QCOMPARE(after.size(), 3);
    QVERIFY(isNear(after[0], before[0]) && isNear(after[1], before[1]) && isNear(after[2], before[2]));
}

void AnnotationSelectionTest::textBoxOfNoRotateCallout()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference callout = builder.createAnnotationFreeText(page, QRectF(10, 10, 190, 140), QRectF(110, 110, 80, 30), "Title", "Subject", "Contents",
                                                                        Qt::AlignLeft, QPointF(20, 20), QPointF(110, 120), AnnotationLineEnding::OpenArrow, AnnotationLineEnding::None);
    SelectionFixture::setEntry(builder, page, "Rotate", PDFObject::createInteger(90));
    SelectionFixture::setEntry(builder, callout, "F", PDFObject::createInteger(PDFAnnotation::NoRotate));
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ callout });

    auto matrix = [&]()
    {
        const PDFAnnotationPtr annotation = PDFAnnotation::parse(&fixture.document->getStorage(), callout);
        QRectF rectangle = annotation->getRectangle();
        return fixture.annotations.prepareTransformations(fixture.pageToDevice(), &fixture.widget, annotation->getEffectiveFlags(),
                                                          fixture.document->getCatalog()->getPage(0), rectangle);
    };
    auto displayedTextBox = [&]()
    {
        return matrix().mapRect(PDFAnnotationManipulator::getFreeTextRectangle(&fixture.document->getStorage(), callout)).normalized();
    };
    auto displayedTip = [&]()
    {
        const std::vector<PDFReal> calloutLine = fixture.numbers(callout, "CL");
        return matrix().map(QPointF(calloutLine[0], calloutLine[1]));
    };

    // The text box is resized - it is, where the user has put it, and the tip of the callout line stays
    const QRectF before = displayedTextBox();
    const QPointF tipBefore = displayedTip();
    QVERIFY(fixture.press(before.topLeft().toPoint()));
    QVERIFY(fixture.move(before.topLeft().toPoint() - QPoint(30, 20)));
    QVERIFY(fixture.release(before.topLeft().toPoint() - QPoint(30, 20)));
    QCOMPARE(fixture.modificationCount, 1);

    QRectF expected = before;
    expected.setTopLeft(before.topLeft() - QPointF(30, 20));
    QVERIFY(SelectionFixture::fuzzyCompare(displayedTextBox(), expected, 2.0));
    QVERIFY(QLineF(displayedTip(), tipBefore).length() < 2.0);
}

void AnnotationSelectionTest::resizeSnapsToOtherAnnotation()
{
    for (const bool isSnappingEnabled : { true, false })
    {
        TwoSquares squares;
        SelectionFixture fixture(squares.document);
        fixture.annotations.setSelectedAnnotations({ squares.first });

        // The corner of the frame is dragged near to the corner of the other square. Snapping is disabled by Ctrl.
        const Qt::KeyboardModifiers modifiers = isSnappingEnabled ? Qt::NoModifier : Qt::ControlModifier;
        QVERIFY(fixture.press(fixture.device(QPointF(110, 90))));
        QVERIFY(fixture.move(fixture.device(QPointF(148, 148)), modifiers));
        QVERIFY(fixture.release(fixture.device(QPointF(148, 148)), modifiers));
        QCOMPARE(fixture.modificationCount, 1);

        const QRectF rectangle = fixture.rectangle(squares.first);
        QVERIFY(SelectionFixture::fuzzyCompare(rectangle, QRectF(50, 50, 98, 98), 1.0) != isSnappingEnabled);
        QCOMPARE(SelectionFixture::fuzzyCompare(rectangle, QRectF(50, 50, 100, 100), 0.01), isSnappingEnabled);
    }
}

void AnnotationSelectionTest::dragAndDropSnaps()
{
    for (const bool isSnappingEnabled : { true, false })
    {
        TwoSquares squares;
        SelectionFixture fixture(squares.document);
        fixture.annotations.setSelectedAnnotations({ squares.first });
        QVERIFY(!fixture.annotations.createAnnotationDragData());

        // The drag and drop operation is prepared by the press on the selected annotation
        QVERIFY(fixture.press(fixture.device(QPointF(80, 70))));
        std::unique_ptr<QMimeData> data(fixture.annotations.createAnnotationDragData());
        QVERIFY(data);
        QVERIFY(fixture.annotations.canAcceptAnnotationDrag(data.get()));

        // The corner of the dragged square is near to the corner of the other square
        const QPoint dropPosition = fixture.device(QPointF(218, 172));
        fixture.annotations.updateAnnotationDropFeedback(data.get(), dropPosition, isSnappingEnabled);
        const std::optional<QPointF> snapPoint = fixture.annotations.getAnnotationDropSnapPoint();
        QCOMPARE(snapPoint.has_value(), isSnappingEnabled);
        if (snapPoint)
        {
            QVERIFY(QLineF(*snapPoint, fixture.pageToDevice().map(QPointF(190, 150))).length() < 0.5);
        }

        QImage image(fixture.widget.getDrawWidget()->getWidget()->size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::white);
        {
            QPainter painter(&image);
            fixture.annotations.drawPostRendering(&painter, image.rect());
        }

        QVERIFY(fixture.annotations.handleAnnotationDrop(data.get(), dropPosition, Qt::MoveAction, isSnappingEnabled));
        QVERIFY(!fixture.annotations.getAnnotationDropSnapPoint());
        QCOMPARE(fixture.modificationCount, 1);
        // The position of the cursor is rounded to pixels, if the annotation does not snap
        QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(squares.first), isSnappingEnabled ? QRectF(190, 150, 60, 40) : QRectF(188, 152, 60, 40), 2.0));
        QCOMPARE(SelectionFixture::fuzzyCompare(fixture.rectangle(squares.first), QRectF(190, 150, 60, 40), 0.01), isSnappingEnabled);
        fixture.release(dropPosition);

        // The feedback is cleared, when the cursor leaves the widget
        fixture.annotations.updateAnnotationDropFeedback(data.get(), QPoint(-100, -100), true);
        fixture.annotations.clearAnnotationDropFeedback();
        QVERIFY(!fixture.annotations.getAnnotationDropSnapPoint());
    }
}

void AnnotationSelectionTest::dragAndDropMovesTextBox()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference callout = builder.createAnnotationFreeText(page, QRectF(10, 10, 190, 140), QRectF(110, 110, 80, 30), "Title", "Subject", "Contents",
                                                                        Qt::AlignLeft, QPointF(20, 20), QPointF(110, 120), AnnotationLineEnding::OpenArrow, AnnotationLineEnding::None);
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ callout });

    // The text box is dragged - the tip of the callout line stays
    QVERIFY(fixture.press(fixture.device(QPointF(150, 125))));
    std::unique_ptr<QMimeData> data(fixture.annotations.createAnnotationDragData());
    QVERIFY(data);
    QVERIFY(fixture.annotations.handleAnnotationDrop(data.get(), fixture.device(QPointF(180, 165)), Qt::MoveAction, false));
    fixture.release(fixture.device(QPointF(180, 165)));
    QCOMPARE(fixture.modificationCount, 1);

    QVERIFY(SelectionFixture::fuzzyCompare(PDFAnnotationManipulator::getFreeTextRectangle(&fixture.document->getStorage(), callout), QRectF(140, 150, 80, 30), 2.0));
    std::vector<PDFReal> calloutLine = fixture.numbers(callout, "CL");
    QVERIFY(std::abs(calloutLine[0] - 20.0) < 0.01 && std::abs(calloutLine[1] - 20.0) < 0.01);

    // The whole annotation is dragged by its callout line
    const QRectF textRectangle = PDFAnnotationManipulator::getFreeTextRectangle(&fixture.document->getStorage(), callout);
    const QPointF onLine = (QPointF(calloutLine[0], calloutLine[1]) + QPointF(calloutLine[2], calloutLine[3])) * 0.5;
    QVERIFY(fixture.press(fixture.device(onLine)));
    data.reset(fixture.annotations.createAnnotationDragData());
    QVERIFY(data);
    QVERIFY(fixture.annotations.handleAnnotationDrop(data.get(), fixture.device(onLine + QPointF(30, 20)), Qt::MoveAction, false));
    fixture.release(fixture.device(onLine + QPointF(30, 20)));
    QCOMPARE(fixture.modificationCount, 2);

    QVERIFY(SelectionFixture::fuzzyCompare(PDFAnnotationManipulator::getFreeTextRectangle(&fixture.document->getStorage(), callout), textRectangle.translated(30, 20), 2.0));
    calloutLine = fixture.numbers(callout, "CL");
    QVERIFY(std::abs(calloutLine[0] - 50.0) < 2.0 && std::abs(calloutLine[1] - 40.0) < 2.0);
}

void AnnotationSelectionTest::interactionScope()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page1 = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference page2 = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference first = builder.createAnnotationSquare(page1, QRectF(50, 50, 60, 40), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    const PDFObjectReference second = builder.createAnnotationSquare(page1, QRectF(150, 150, 40, 40), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    const PDFObjectReference third = builder.createAnnotationSquare(page2, QRectF(50, 50, 60, 40), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    SelectionFixture fixture(builder.build());

    // Handles and dragging work with the annotations of a single page. If the selection
    // spans several pages, then the user is told about it during the whole interaction.
    fixture.annotations.setSelectedAnnotations({ first, second });
    QVERIFY(fixture.annotations.getInteractionScopeText(0).isEmpty());

    fixture.annotations.setSelectedAnnotations({ first, second, third });
    QVERIFY(fixture.annotations.getInteractionScopeText(0).contains("2 of 3"));
    QVERIFY(fixture.annotations.getInteractionScopeText(1).contains("1 of 3"));

    // The handles change the annotations of the page (the text is a part of the feedback of
    // the interaction; fonts are not available on the offscreen platform, so it is just drawn)
    const QRectF frame = fixture.pageToDevice().mapRect(QRectF(50, 50, 140, 140)).normalized();
    QVERIFY(fixture.press(frame.bottomRight().toPoint()));
    QVERIFY(fixture.move(frame.bottomRight().toPoint() + QPoint(40, 40), Qt::ControlModifier));

    QImage image(fixture.widget.getDrawWidget()->getWidget()->size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::white);
    {
        QPainter painter(&image);
        fixture.annotations.drawPostRendering(&painter, image.rect());
    }

    QVERIFY(fixture.release(frame.bottomRight().toPoint() + QPoint(40, 40), Qt::ControlModifier));
    QCOMPARE(fixture.modificationCount, 1);
    QVERIFY(!SelectionFixture::fuzzyCompare(fixture.rectangle(first), QRectF(50, 50, 60, 40), 1.0));
    QVERIFY(SelectionFixture::fuzzyCompare(fixture.rectangle(third), QRectF(50, 50, 60, 40), 0.01));
}

void AnnotationSelectionTest::previewIsResultOfOperation()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference line = builder.createAnnotationLine(page, QRectF(0, 0, 300, 300), QPointF(50, 150), QPointF(150, 150), 1.0, Qt::red, Qt::blue,
                                                                 "Title", "Subject", "100 pt", AnnotationLineEnding::None, AnnotationLineEnding::None, 0.0, 0.0, 0.0, true, true);
    SelectionFixture::setEntry(builder, line, "IT", PDFObject::createName("LineDimension"));
    const PDFObjectReference stamp = builder.createAnnotationStamp(page, QRectF(20, 20, 120, 40), Stamp::Approved, "Title", "Subject", "Contents");
    const PDFObjectReference callout = builder.createAnnotationFreeText(page, QRectF(160, 160, 130, 130), QRectF(210, 250, 80, 30), "Title", "Subject", "Contents",
                                                                        Qt::AlignLeft, QPointF(170, 170), QPointF(210, 260), AnnotationLineEnding::OpenArrow, AnnotationLineEnding::None);
    SelectionFixture fixture(builder.build());

    // Point of a measurement is dragged - the preview displays the new measured value
    fixture.annotations.setSelectedAnnotations({ line });
    QVERIFY(!fixture.annotations.getInteractionPreview(line));
    QVERIFY(fixture.press(fixture.device(QPointF(150, 150))));
    QVERIFY(fixture.move(fixture.device(QPointF(250, 150)), Qt::ControlModifier));
    PDFAnnotationPtr preview = fixture.annotations.getInteractionPreview(line);
    QVERIFY(preview);
    QCOMPARE(preview->getContents(), QString("200 pt"));
    QCOMPARE(fixture.contents(line), QString("100 pt"));
    QCOMPARE(fixture.modificationCount, 0);

    QImage image(fixture.widget.getDrawWidget()->getWidget()->size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::white);
    {
        QPainter painter(&image);
        fixture.annotations.drawPostRendering(&painter, image.rect());
    }
    // The preview of the line is drawn - there is a red pixel behind the old end of the line
    const QPoint onNewPart = fixture.device(QPointF(220, 150));
    bool hasLinePixel = false;
    for (int dy = -2; dy <= 2; ++dy)
    {
        const QColor color = image.pixelColor(onNewPart + QPoint(0, dy));
        hasLinePixel = hasLinePixel || (color.red() > color.green() + 40 && color.red() > color.blue() + 40);
    }
    QVERIFY(hasLinePixel);

    QVERIFY(fixture.release(fixture.device(QPointF(250, 150)), Qt::ControlModifier));
    QCOMPARE(fixture.contents(line), QString("200 pt"));
    QVERIFY(!fixture.annotations.getInteractionPreview(line));

    // Text box is resized - the preview has the new text box
    fixture.annotations.setSelectedAnnotations({ callout });
    const QRectF textFrame = fixture.pageToDevice().mapRect(QRectF(210, 250, 80, 30)).normalized();
    QVERIFY(fixture.press(textFrame.topLeft().toPoint()));
    QVERIFY(fixture.move(textFrame.topLeft().toPoint() - QPoint(20, 20), Qt::ControlModifier));
    preview = fixture.annotations.getInteractionPreview(callout);
    QVERIFY(preview);
    const PDFFreeTextAnnotation* freeTextPreview = dynamic_cast<const PDFFreeTextAnnotation*>(preview.data());
    QVERIFY(freeTextPreview);
    QVERIFY(freeTextPreview->getTextRectangle().width() > 85.0);
    QVERIFY(freeTextPreview->getTextRectangle().height() > 35.0);
    QVERIFY(SelectionFixture::fuzzyCompare(PDFAnnotationManipulator::getFreeTextRectangle(&fixture.document->getStorage(), callout), QRectF(210, 250, 80, 30), 0.01));

    // Escape cancels the interaction, nothing is changed
    QVERIFY(fixture.key(Qt::Key_Escape));
    QVERIFY(!fixture.annotations.getInteractionPreview(callout));
    QCOMPARE(fixture.modificationCount, 1);

    // A stamp is displayed by its appearance stream, which is transformed by the preview.
    // A square, which is resized together with it, is displayed as the result of the operation.
    // The size of the stamp is given by the width of its text (it depends on the font of the
    // system), so the handle is taken from the displayed frame, not from the created rectangle.
    const QRectF stampFrame = fixture.displayedRectangle(stamp);
    fixture.annotations.setSelectedAnnotations({ stamp });
    QVERIFY(fixture.press(stampFrame.bottomRight().toPoint()));
    QVERIFY(fixture.move(stampFrame.bottomRight().toPoint() + QPoint(20, 20), Qt::ControlModifier));
    QVERIFY(!fixture.annotations.getInteractionPreview(stamp));
    QVERIFY(fixture.key(Qt::Key_Escape));
    QCOMPARE(fixture.modificationCount, 1);
}

void AnnotationSelectionTest::newInlineTextToolShowsTextCursor()
{
    // The action is destroyed after the fixture (the tool manager uses it)
    QAction action;
    action.setCheckable(true);
    PDFDocumentBuilder builder;
    builder.appendPage(QRectF(0, 0, 300, 300));
    SelectionFixture fixture(builder.build());
    fixture.widget.show();
    fixture.widget.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&fixture.widget));

    PDFCreateFreeTextTool* tool = new PDFCreateFreeTextTool(fixture.widget.getDrawWidgetProxy(), &fixture.tools, &action, &fixture.widget);
    fixture.tools.addTool(tool);
    tool->setDocument(PDFModifiedDocument(fixture.document, nullptr));
    tool->setActive(true);

    // The text box being drawn is shown by its frame only (the inside is the page)
    QWidget* drawWidget = fixture.widget.getDrawWidget()->getWidget();
    const QPoint first = fixture.device(QPointF(50, 200));
    const QPoint second = fixture.device(QPointF(150, 170));
    QTest::mouseMove(drawWidget, first);
    QTest::mouseClick(drawWidget, Qt::LeftButton, Qt::NoModifier, first);
    QTest::mouseMove(drawWidget, second);
    const QImage rubberBand = drawWidget->grab().toImage();
    const QRect band = QRect(first, second).normalized();
    QCOMPARE(QColor(rubberBand.pixel(band.center())).rgb(), QColor(Qt::white).rgb());
    QVERIFY(QColor(rubberBand.pixel(band.left(), band.center().y())).rgb() != QColor(Qt::white).rgb());
    QTest::mouseClick(drawWidget, Qt::LeftButton, Qt::NoModifier, second);

    // The editor has the focus and a text cursor before the first character: the empty
    // line is laid out (height of the font) and centered in the box
    QTextEdit* editor = fixture.annotations.getInlineTextEditor();
    QVERIFY(editor);
    QVERIFY(editor->hasFocus());
    const QRect cursor = editor->cursorRect();
    QVERIFY(cursor.height() >= editor->fontMetrics().height() - 2);
    QVERIFY(qAbs(cursor.center().y() - editor->height() / 2) <= 2);

    // The cursor is drawn (it blinks: it is visible in one of the images)
    bool isCursorDrawn = false;
    for (int i = 0; i < 8 && !isCursorDrawn; ++i)
    {
        const QImage image = editor->grab().toImage();
        isCursorDrawn = QColor(image.pixel(cursor.center())).lightness() < 128;
        QTest::qWait(100);
    }
    QVERIFY(isCursorDrawn);

    // The zoom changes the font of the editor (also the first update of a real window):
    // the empty line is laid out again, the cursor is still drawn and centered
    const PDFReal zoom = fixture.widget.getDrawWidgetProxy()->getZoom();
    const int fontPixelSize = editor->font().pixelSize();
    fixture.widget.getDrawWidgetProxy()->zoom(zoom * 1.6);
    QTRY_VERIFY(editor->font().pixelSize() > fontPixelSize);
    const QRect zoomedCursor = editor->cursorRect();
    QVERIFY(zoomedCursor.height() >= editor->fontMetrics().height() - 2);
    QVERIFY(qAbs(zoomedCursor.center().y() - editor->height() / 2) <= 2);
    isCursorDrawn = false;
    for (int i = 0; i < 8 && !isCursorDrawn; ++i)
    {
        const QImage image = editor->grab().toImage();
        isCursorDrawn = QColor(image.pixel(zoomedCursor.center())).lightness() < 128;
        QTest::qWait(100);
    }
    QVERIFY(isCursorDrawn);

    fixture.annotations.finishInlineTextEditing(false);
}

void AnnotationSelectionTest::inlineTextIsNotResizedBelowItsText()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    PDFFreeTextStyle style;
    style.fontSize = 12.0;
    const PDFObjectReference freeText = builder.createAnnotationFreeText(page, QRectF(50, 100, 150, 60), "Title", QString(), "Some text", style, false);
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(50, 220, 100, 40), 1.0, QColor(), Qt::black, "Title", QString(), QString());
    SelectionFixture fixture(builder.build());
    const QSizeF textSize = PDFAnnotationManipulator::getFreeTextSize("Some text", style.fontFamily, style.fontSize);

    // The bottom right handle is dragged over the top left corner: the frame stops at the
    // size of the text, its top left corner stays
    fixture.annotations.setSelectedAnnotations({ freeText });
    QRectF frame = fixture.pageToDevice().mapRect(fixture.rectangle(freeText)).normalized();
    QVERIFY(fixture.press(frame.bottomRight().toPoint()));
    QVERIFY(fixture.move(frame.topLeft().toPoint() + QPoint(-20, -20), Qt::ControlModifier));
    QVERIFY(fixture.release(frame.topLeft().toPoint() + QPoint(-20, -20), Qt::ControlModifier));
    QCOMPARE(fixture.modificationCount, 1);
    QRectF rectangle = fixture.rectangle(freeText);
    QVERIFY(qAbs(rectangle.width() - textSize.width()) < 1.0);
    QVERIFY(qAbs(rectangle.height() - textSize.height()) < 1.0);
    QVERIFY(qAbs(rectangle.left() - 50.0) < 0.5);
    QVERIFY(qAbs(rectangle.bottom() - 160.0) < 0.5);

    // It can be enlarged
    frame = fixture.pageToDevice().mapRect(rectangle).normalized();
    QVERIFY(fixture.press(frame.bottomRight().toPoint()));
    QVERIFY(fixture.move(frame.bottomRight().toPoint() + QPoint(40, 30), Qt::ControlModifier));
    QVERIFY(fixture.release(frame.bottomRight().toPoint() + QPoint(40, 30), Qt::ControlModifier));
    QVERIFY(fixture.rectangle(freeText).width() > textSize.width() + 10.0);

    // Other annotations are resized freely
    fixture.annotations.setSelectedAnnotations({ square });
    frame = fixture.pageToDevice().mapRect(fixture.rectangle(square)).normalized();
    QVERIFY(fixture.press(frame.bottomRight().toPoint()));
    QVERIFY(fixture.move(frame.topLeft().toPoint() + QPoint(-20, -20), Qt::ControlModifier));
    QVERIFY(fixture.release(frame.topLeft().toPoint() + QPoint(-20, -20), Qt::ControlModifier));
    QVERIFY(fixture.rectangle(square).width() < 10.0);
}

void AnnotationSelectionTest::editedInlineTextKeepsItsSize()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    PDFFreeTextStyle style;
    style.fontSize = 12.0;
    const PDFObjectReference freeText = builder.createAnnotationFreeText(page, QRectF(50, 150, 150, 60), "Title", QString(), "A text", style, false);
    SelectionFixture fixture(builder.build());
    auto textBox = [&fixture, freeText]()
    {
        return PDFAnnotationManipulator::getFreeTextRectangle(&fixture.document->getStorage(), freeText).normalized();
    };

    // A shorter text: the box keeps its size
    QVERIFY(fixture.annotations.startInlineTextEditing(freeText, 0));
    fixture.annotations.getInlineTextEditor()->setPlainText("Hi");
    fixture.annotations.finishInlineTextEditing(true);
    QCOMPARE(fixture.modificationCount, 1);
    QCOMPARE(fixture.contents(freeText), QString("Hi"));
    QVERIFY(SelectionFixture::fuzzyCompare(textBox(), QRectF(50, 150, 150, 60), 0.01));

    // A text, which does not fit: the box grows, its top left corner stays
    const QString longText = "A much longer line of text, wider than the box\nSecond line\nThird line\nFourth line";
    QVERIFY(fixture.annotations.startInlineTextEditing(freeText, 0));
    fixture.annotations.getInlineTextEditor()->setPlainText(longText);
    fixture.annotations.finishInlineTextEditing(true);
    const QSizeF size = PDFAnnotationManipulator::getFreeTextSize(longText, style.fontFamily, style.fontSize, 250.0);
    const QRectF grown = textBox();
    QVERIFY(qAbs(grown.left() - 50.0) < 0.01);
    QVERIFY(qAbs(grown.bottom() - 210.0) < 0.01);
    QVERIFY(grown.width() > 150.0 && qAbs(grown.width() - size.width()) < 0.01);
    QVERIFY(grown.height() > 60.0 && qAbs(grown.height() - size.height()) < 0.01);
}

void AnnotationSelectionTest::inlineTextMenuHasNoPopupAndReply()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference freeText = builder.createAnnotationFreeText(page, QRectF(150, 200, 100, 50), "Title", "Subject", "Contents", Qt::AlignLeft);
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(20, 20, 60, 40), 1.0, QColor(), Qt::red, "Title", QString(), QString());
    const PDFObjectReference note = builder.createAnnotationText(page, QRectF(200, 20, 24, 24), TextAnnotationIcon::Comment, "Title", QString(), "Note", false);
    const PDFObjectReference circle = builder.createAnnotationCircle(page, QRectF(20, 100, 40, 40), 1.0, QColor(), Qt::red, "Title", QString(), QString());
    const PDFObjectReference line = builder.createAnnotationLine(page, QRectF(), QPointF(100, 100), QPointF(140, 140), 1.0, QColor(), Qt::red, "Title", QString(), QString(),
                                                                 AnnotationLineEnding::OpenArrow, AnnotationLineEnding::OpenArrow);
    const PDFObjectReference polygon = builder.createAnnotationPolygon(page, QPolygonF({ QPointF(20, 160), QPointF(60, 160), QPointF(40, 190) }), 1.0, QColor(), Qt::red, "Title", QString(), QString());
    const PDFObjectReference polyline = builder.createAnnotationPolyline(page, QPolygonF({ QPointF(100, 160), QPointF(140, 160), QPointF(120, 190) }), 1.0, QColor(), Qt::red, "Title", QString(), QString(),
                                                                         AnnotationLineEnding::None, AnnotationLineEnding::None);
    const PDFObjectReference ink = builder.createAnnotationInk(page, QPolygonF({ QPointF(200, 100), QPointF(240, 120), QPointF(260, 100) }), 2.0, Qt::blue, "Title", QString(), QString());
    SelectionFixture fixture(builder.build());

    // An inline text and the shapes are drawn objects: no popup window, no reply
    fixture.annotations.setSelectedAnnotations({ freeText });
    std::map<QString, bool> actions = SelectionFixture::menuActions([&]() { fixture.press(fixture.device(QPointF(200, 225)), Qt::NoModifier, Qt::RightButton); });
    QVERIFY(actions.count("Edit..."));
    QVERIFY(!actions.count("Show Popup Window"));
    QVERIFY(!actions.count("Reply..."));

    fixture.annotations.setSelectedAnnotations({ square });
    actions = SelectionFixture::menuActions([&]() { fixture.press(fixture.device(QPointF(50, 40)), Qt::NoModifier, Qt::RightButton); });
    QVERIFY(actions.count("Edit..."));
    QVERIFY(!actions.count("Show Popup Window"));
    QVERIFY(!actions.count("Reply..."));

    // A sticky note keeps them
    fixture.annotations.setSelectedAnnotations({ note });
    actions = SelectionFixture::menuActions([&]() { fixture.press(fixture.device(QPointF(212, 32)), Qt::NoModifier, Qt::RightButton); });
    QVERIFY(actions.count("Show Popup Window"));
    QVERIFY(actions.count("Reply..."));

    // All the shapes (lines, arrows, rectangles, ellipses, polygons, polylines), not the pen
    auto hasEntries = [&fixture](PDFObjectReference annotation)
    {
        const PDFAnnotationPtr parsed = PDFAnnotation::parse(&fixture.document->getStorage(), annotation);
        return PDFWidgetAnnotationManager::hasPopupMenuEntries(parsed.data());
    };
    for (PDFObjectReference shape : { freeText, square, circle, line, polygon, polyline })
    {
        QVERIFY(!hasEntries(shape));
    }
    QVERIFY(hasEntries(note));
    QVERIFY(hasEntries(ink));
}

void AnnotationSelectionTest::editDialogKeepsInlineTextSize()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    PDFFreeTextStyle style;
    style.fontSize = 12.0;
    const PDFObjectReference freeText = builder.createAnnotationFreeText(page, QRectF(50, 150, 150, 60), "Title", QString(), "A longer text", style, false);
    SelectionFixture fixture(builder.build());
    fixture.annotations.setSelectedAnnotations({ freeText });

    // Edit... - a shorter text, OK
    bool isTextEdited = false;
    auto onDialog = [&isTextEdited](QDialog* dialog)
    {
        QPlainTextEdit* textEdit = dialog->findChild<QPlainTextEdit*>("textEdit");
        if (textEdit && textEdit->toPlainText() == "A longer text")
        {
            textEdit->setPlainText("Hi");
            isTextEdited = true;
        }
        isTextEdited ? dialog->accept() : dialog->reject();
    };
    auto showMenu = [&]() { fixture.press(fixture.device(QPointF(120, 180)), Qt::NoModifier, Qt::RightButton); };
    QVERIFY(SelectionFixture::triggerMenuAction(showMenu, "Edit...", onDialog));
    QVERIFY(isTextEdited);
    QCOMPARE(fixture.modificationCount, 1);
    QCOMPARE(fixture.contents(freeText), QString("Hi"));

    // The text box keeps its size (it does not shrink to the text)
    const QRectF textBox = PDFAnnotationManipulator::getFreeTextRectangle(&fixture.document->getStorage(), freeText).normalized();
    QVERIFY(SelectionFixture::fuzzyCompare(textBox, QRectF(50, 150, 150, 60), 0.01));
}

QTEST_MAIN(AnnotationSelectionTest)

#include "tst_annotationselectiontest.moc"
