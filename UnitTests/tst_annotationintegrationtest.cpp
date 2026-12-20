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

#include "pdfannotation.h"
#include "pdfannotationmanipulator.h"
#include "pdfdocumentbuilder.h"
#include "pdfdocumentreader.h"
#include "pdfdocumentwriter.h"
#include "pdfdrawwidget.h"
#include "pdfdrawspacecontroller.h"
#include "pdfwidgetannotation.h"
#include "pdfwidgettool.h"
#include "pdfadvancedtools.h"
#include "pdfcms.h"
#include "pdfprogress.h"

#include "pdfsidebarwidget.h"
#include "pdfundoredomanager.h"
#include "pdfviewersettings.h"
#include "pdfannotationstyletoolbar.h"

#include <QtTest>
#include <QAction>
#include <QBuffer>
#include <QTreeView>
#include <QItemSelectionModel>
#include <QListView>
#include <QMenu>
#include <QTimer>
#include <QToolButton>

#include <array>
#include <vector>

using namespace pdf;

/// Tests of the annotation editing, which need the parts of the application shell - the history
/// of the document (undo/redo), the sidebar with the list of the notes, and saving and reopening
/// of the edited document.
class AnnotationIntegrationTest : public QObject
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
    void undoRedoOfThread();
    void undoRedoOfGeometry();
    void sidebarSelectionIsSynchronized();
    void editedDocumentIsSavedAndReopened();
    void outlineItemDeleteHasShortcut();
    void fillOfSelectedAnnotations();
    void backgroundOfInlineText();
    void styleOfSelectedInlineTextIsRemembered();
    void verticalTextOfSelectedInlineText();
    void lineStyleOfSelectedStrokes();
    void dashedStrokeIsDrawnByRenderers();
    void filledPolylineIsFilled();

private:
    QTemporaryDir m_settingsDirectory;
};

/// The widget, the annotation manager, the history of the document and the sidebar are connected
/// the same way, as the application connects them - a modified document creates an undo step and
/// it is set to all components, undo/redo requests the change of the document.
struct IntegrationFixture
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
    pdfviewer::PDFUndoRedoManager undoRedo{ nullptr };
    pdfviewer::PDFViewerSettings settings{ nullptr };
    std::unique_ptr<pdfviewer::PDFSidebarWidget> sidebar;

    explicit IntegrationFixture(PDFDocument initialDocument) :
        document(new PDFDocument(std::move(initialDocument)))
    {
        widget.resize(800, 800);
        widget.getDrawWidget()->getWidget()->resize(800, 800);
        widget.setAnnotationManager(&annotations);
        widget.setToolManager(&tools);
        widget.getDrawWidgetProxy()->setProgress(&progress);

        // The application sets the limits of the history from its settings (there is no history by default)
        undoRedo.setMaximumSteps(10, 10);
        sidebar.reset(new pdfviewer::PDFSidebarWidget(widget.getDrawWidgetProxy(), nullptr, &settings, false, nullptr));
        apply(PDFModifiedDocument(document, nullptr));

        QObject::connect(&annotations, &PDFWidgetAnnotationManager::documentModified, &annotations, [this](PDFModifiedDocument modified)
        {
            PDFDocumentPointer oldDocument = document;
            document = modified;
            undoRedo.createUndo(modified, oldDocument);
            apply(PDFModifiedDocument(document, nullptr, modified.getFlags()));
        });

        QObject::connect(&undoRedo, &pdfviewer::PDFUndoRedoManager::documentChangeRequest, &annotations, [this](PDFModifiedDocument modified)
        {
            document = modified;
            apply(modified);
        });
    }

    ~IntegrationFixture()
    {
        sidebar.reset();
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
        sidebar->setDocument(modified, {});
    }

    std::vector<PDFObjectReference> pageAnnotations() const
    {
        return document->getCatalog()->getPage(0)->getAnnotations();
    }

    QRectF rectangle(PDFObjectReference annotation) const
    {
        const PDFAnnotationPtr parsed = PDFAnnotation::parse(&document->getStorage(), annotation);
        return parsed ? parsed->getRectangle().normalized() : QRectF();
    }

    bool key(int key, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
    {
        QKeyEvent event(QEvent::KeyPress, key, modifiers);
        event.ignore();
        annotations.keyPressEvent(&widget, &event);
        return event.isAccepted();
    }
};

void AnnotationIntegrationTest::initTestCase()
{
    QVERIFY(m_settingsDirectory.isValid());
    QCoreApplication::setOrganizationName("PDF4QT-Tests");
    QCoreApplication::setApplicationName("AnnotationIntegration");
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDirectory.path());
}

void AnnotationIntegrationTest::undoRedoOfThread()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(50, 50, 60, 40), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    IntegrationFixture fixture(builder.build());

    // A reply is written, the thread is cut and pasted. Each operation is a single step of the history.
    const size_t baseCount = fixture.pageAnnotations().size();
    QVERIFY(!fixture.undoRedo.canUndo());
    QVERIFY(fixture.annotations.addAnnotationReply(square, "I do not agree."));
    QVERIFY(fixture.undoRedo.canUndo());
    const size_t countWithReply = fixture.pageAnnotations().size();
    QCOMPARE(PDFAnnotationManipulator::getReplies(&fixture.document->getStorage(), page, square).size(), size_t(1));

    fixture.annotations.setSelectedAnnotations({ square });
    fixture.annotations.cutSelectedAnnotations();
    QVERIFY(fixture.pageAnnotations().empty());

    // Undo returns the whole thread with its references
    fixture.undoRedo.doUndo();
    QCOMPARE(fixture.pageAnnotations().size(), countWithReply);
    const std::vector<PDFObjectReference> replies = PDFAnnotationManipulator::getReplies(&fixture.document->getStorage(), page, square);
    QCOMPARE(replies.size(), size_t(1));
    QCOMPARE(PDFAnnotation::parse(&fixture.document->getStorage(), replies.front())->getContents(), QString("I do not agree."));
    QVERIFY(fixture.undoRedo.canRedo());

    // Redo cuts it again, the second undo removes the reply
    fixture.undoRedo.doRedo();
    QVERIFY(fixture.pageAnnotations().empty());
    fixture.undoRedo.doUndo();
    fixture.undoRedo.doUndo();
    QVERIFY(!fixture.undoRedo.canUndo());
    QVERIFY(PDFAnnotationManipulator::getReplies(&fixture.document->getStorage(), page, square).empty());
    QVERIFY(fixture.pageAnnotations().size() < countWithReply);

    // The clipboard still has the thread - it is pasted as a single step
    QCOMPARE(fixture.pageAnnotations().size(), baseCount);
    fixture.annotations.pasteAnnotations(std::nullopt, true);
    QCOMPARE(fixture.pageAnnotations().size(), baseCount + countWithReply);
    fixture.undoRedo.doUndo();
    QCOMPARE(fixture.pageAnnotations().size(), baseCount);
    QVERIFY(!fixture.undoRedo.canUndo());
}

void AnnotationIntegrationTest::undoRedoOfGeometry()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference polygon = builder.createAnnotationPolygon(page, { QPointF(50, 50), QPointF(150, 50), QPointF(100, 150) }, 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(200, 200, 60, 40), 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    IntegrationFixture fixture(builder.build());

    const QRectF polygonRectangle = fixture.rectangle(polygon);
    const QRectF squareRectangle = fixture.rectangle(square);

    // Several annotations are moved by the keyboard - it is a single step of the history
    fixture.annotations.setSelectedAnnotations({ polygon, square });
    QVERIFY(fixture.key(Qt::Key_Right, Qt::ShiftModifier));
    QVERIFY(fixture.rectangle(polygon) != polygonRectangle);
    QVERIFY(fixture.rectangle(square) != squareRectangle);

    fixture.undoRedo.doUndo();
    QCOMPARE(fixture.rectangle(polygon), polygonRectangle);
    QCOMPARE(fixture.rectangle(square), squareRectangle);
    QVERIFY(!fixture.undoRedo.canUndo());

    // The selection survives the undo (the annotations still exist)
    QVERIFY(fixture.annotations.isAnnotationSelected(polygon));
    QVERIFY(fixture.annotations.isAnnotationSelected(square));

    fixture.undoRedo.doRedo();
    QVERIFY(fixture.rectangle(polygon) != polygonRectangle);

    // The numerical rectangle and the rotation
    QVERIFY(fixture.annotations.setAnnotationRectangle(square, QRectF(100, 100, 120, 80)));
    fixture.annotations.setSelectedAnnotations({ square });
    fixture.annotations.rotateSelectedAnnotations(90.0);
    QVERIFY(qAbs(fixture.rectangle(square).width() - 80.0) < 0.01);
    fixture.undoRedo.doUndo();
    QVERIFY(qAbs(fixture.rectangle(square).width() - 120.0) < 0.01);
    fixture.undoRedo.doUndo();
    QCOMPARE(fixture.rectangle(square).size(), squareRectangle.size());

    // An annotation, which is removed by the undo, is removed from the selection
    fixture.annotations.setSelectedAnnotations({ square });
    fixture.annotations.copySelectedAnnotations();
    fixture.annotations.pasteAnnotations(std::nullopt, true);
    const std::vector<PDFObjectReference> pasted = fixture.annotations.getSelectedAnnotations();
    QCOMPARE(pasted.size(), size_t(1));
    QVERIFY(pasted.front() != square);
    fixture.undoRedo.doUndo();
    QVERIFY(!fixture.annotations.isAnnotationSelected(pasted.front()));
}

void AnnotationIntegrationTest::sidebarSelectionIsSynchronized()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference first = builder.createAnnotationSquare(page, QRectF(50, 50, 60, 40), 1.0, Qt::yellow, Qt::black, "Alice", "Subject", "First contents");
    const PDFObjectReference second = builder.createAnnotationSquare(page, QRectF(150, 150, 40, 40), 1.0, Qt::green, Qt::black, "Bob", "Subject", "Second contents");
    const PDFObjectReference third = builder.createAnnotationCircle(page, QRectF(200, 50, 40, 40), 1.0, Qt::green, Qt::black, "Bob", "Subject", "Third contents");
    IntegrationFixture fixture(builder.build());

    QTreeView* notesView = fixture.sidebar->findChild<QTreeView*>("notesTreeView");
    QVERIFY(notesView);
    QAbstractItemModel* model = notesView->model();
    QItemSelectionModel* selectionModel = notesView->selectionModel();

    // Leaves of the tree (page / author / note) and their texts
    auto getLeaves = [model]()
    {
        std::vector<QModelIndex> leaves;
        std::vector<QModelIndex> stack = { QModelIndex() };
        while (!stack.empty())
        {
            const QModelIndex parent = stack.back();
            stack.pop_back();
            for (int row = 0; row < model->rowCount(parent); ++row)
            {
                const QModelIndex index = model->index(row, 0, parent);
                if (model->rowCount(index) == 0)
                {
                    leaves.push_back(index);
                }
                else
                {
                    stack.push_back(index);
                }
            }
        }
        return leaves;
    };

    auto findLeaf = [&](const QString& text)
    {
        for (const QModelIndex& index : getLeaves())
        {
            if (index.data(Qt::DisplayRole).toString().contains(text))
            {
                return index;
            }
        }
        return QModelIndex();
    };

    QCOMPARE(getLeaves().size(), size_t(3));
    QVERIFY(findLeaf("First contents").isValid());
    QVERIFY(selectionModel->selectedIndexes().isEmpty());

    // Selection on the page selects the notes...
    fixture.annotations.setSelectedAnnotations({ first, third });
    QCOMPARE(selectionModel->selectedIndexes().size(), 2);
    QVERIFY(selectionModel->isSelected(findLeaf("First contents")));
    QVERIFY(selectionModel->isSelected(findLeaf("Third contents")));
    QVERIFY(!selectionModel->isSelected(findLeaf("Second contents")));

    fixture.annotations.clearSelection();
    QVERIFY(selectionModel->selectedIndexes().isEmpty());

    // ...and selection of the notes selects the annotations on the page
    selectionModel->select(findLeaf("Second contents"), QItemSelectionModel::ClearAndSelect);
    QVERIFY(fixture.annotations.isAnnotationSelected(second));
    QCOMPARE(fixture.annotations.getSelectedAnnotations().size(), size_t(1));

    selectionModel->select(findLeaf("Third contents"), QItemSelectionModel::Select);
    QCOMPARE(fixture.annotations.getSelectedAnnotations().size(), size_t(2));
    QVERIFY(fixture.annotations.isAnnotationSelected(third));

    // The list is rebuilt, when the document is modified - the selection stays on both sides
    QVERIFY(fixture.key(Qt::Key_Right));
    QVERIFY(fixture.undoRedo.canUndo());
    QCOMPARE(fixture.annotations.getSelectedAnnotations().size(), size_t(2));
    QCOMPARE(selectionModel->selectedIndexes().size(), 2);
    QVERIFY(selectionModel->isSelected(findLeaf("Second contents")));
    QVERIFY(selectionModel->isSelected(findLeaf("Third contents")));

    // Deleted annotations disappear from the list
    QVERIFY(fixture.key(Qt::Key_Delete));
    QCOMPARE(getLeaves().size(), size_t(1));
    QVERIFY(selectionModel->selectedIndexes().isEmpty());
    QVERIFY(!fixture.annotations.hasSelection());

    fixture.undoRedo.doUndo();
    QCOMPARE(getLeaves().size(), size_t(3));
}

void AnnotationIntegrationTest::outlineItemDeleteHasShortcut()
{
    PDFDocumentBuilder builder;
    builder.appendPage(QRectF(0, 0, 300, 300));
    IntegrationFixture fixture(builder.build());

    // The Delete key deletes the current outline item (new object name, so an empty
    // shortcut stored in the settings by the old version does not replace it)
    pdfviewer::PDFSidebarWidget editableSidebar(fixture.widget.getDrawWidgetProxy(), nullptr, &fixture.settings, true, nullptr);
    QAction* outlineDelete = editableSidebar.findChild<QAction*>("actionOutlineDeleteItem");
    QVERIFY(outlineDelete);
    QCOMPARE(outlineDelete->shortcut(), QKeySequence(QKeySequence::Delete));
}

void AnnotationIntegrationTest::editedDocumentIsSavedAndReopened()
{
    // Annotations, which are hard to edit - the annotation does not refer to its page, the media box
    // of the page is inherited, and the polygon is defined by a path without the vertices
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference polygon = builder.createAnnotationPolygon(page, { QPointF(50, 50), QPointF(150, 50), QPointF(100, 150) }, 1.0, Qt::yellow, Qt::black, "Title", "Subject", "Contents");
    const PDFObjectReference line = builder.createAnnotationLine(page, QRectF(0, 0, 300, 300), QPointF(50, 200), QPointF(150, 200), 1.0, Qt::red, Qt::blue,
                                                                 "Title", "Subject", "100 pt", AnnotationLineEnding::None, AnnotationLineEnding::None, 0.0, 0.0, 0.0, true, true);

    auto setEntry = [&builder](PDFObjectReference reference, const char* key, PDFObject value)
    {
        PDFObjectFactory factory;
        factory.beginDictionary();
        factory.beginDictionaryItem(key);
        factory << value;
        factory.endDictionaryItem();
        factory.endDictionary();
        builder.mergeTo(reference, factory.takeObject());
    };

    PDFObjectFactory pathFactory;
    pathFactory.beginArray();
    pathFactory << std::vector<PDFReal>{ 50, 50 } << std::vector<PDFReal>{ 150, 50 } << std::vector<PDFReal>{ 100, 150 };
    pathFactory.endArray();
    setEntry(polygon, "Path", pathFactory.takeObject());
    setEntry(polygon, "Vertices", PDFObject());
    setEntry(polygon, "P", PDFObject());
    setEntry(line, "P", PDFObject());
    setEntry(line, "IT", PDFObject::createName("LineDimension"));

    // The media box is moved to the node of the page tree
    const PDFObject pageObject = builder.getObjectByReference(page);
    const PDFDictionary* pageDictionary = builder.getDictionaryFromObject(pageObject);
    const PDFObject parentObject = pageDictionary->get("Parent");
    QVERIFY(parentObject.isReference());
    PDFObjectFactory mediaBoxFactory;
    mediaBoxFactory.beginDictionary();
    mediaBoxFactory.beginDictionaryItem("MediaBox");
    mediaBoxFactory << QRectF(0, 0, 300, 300);
    mediaBoxFactory.endDictionaryItem();
    mediaBoxFactory.endDictionary();
    builder.mergeTo(parentObject.getReference(), mediaBoxFactory.takeObject());
    setEntry(page, "MediaBox", PDFObject());

    IntegrationFixture fixture(builder.build());

    // The annotations are edited by the manager
    fixture.annotations.setSelectedAnnotations({ polygon });
    QVERIFY(fixture.key(Qt::Key_Left, Qt::AltModifier));
    QVERIFY(fixture.key(Qt::Key_Up, Qt::ShiftModifier));
    fixture.annotations.setSelectedAnnotations({ line });
    fixture.annotations.rotateSelectedAnnotations(90.0);
    QVERIFY(fixture.annotations.setAnnotationRectangle(polygon, QRectF(40, 40, 150, 140)));

    // The document is written and read again
    QBuffer buffer;
    QVERIFY(buffer.open(QBuffer::ReadWrite));
    PDFDocumentWriter writer(nullptr);
    QVERIFY(writer.write(&buffer, fixture.document.data()));

    PDFDocumentReader reader(nullptr, [](bool*) { return QString(); }, true, false);
    const PDFDocument reopened = reader.readFromBuffer(buffer.data());
    QCOMPARE(reader.getReadingResult(), PDFDocumentReader::Result::OK);

    // The annotations of the reopened document are the edited annotations - the geometry, the
    // text and also the appearance streams (they are, what is displayed) are the same
    bool hasAppearance = false;
    const std::vector<PDFObjectReference> oldAnnotations = fixture.pageAnnotations();
    const std::vector<PDFObjectReference> newAnnotations = reopened.getCatalog()->getPage(0)->getAnnotations();
    QCOMPARE(newAnnotations.size(), oldAnnotations.size());
    QVERIFY(!oldAnnotations.empty());

    // Content of the normal appearance stream of the annotation
    auto getAppearance = [](const PDFDocument& currentDocument, PDFObjectReference annotation)
    {
        const PDFDictionary* dictionary = currentDocument.getDictionaryFromObject(currentDocument.getObjectByReference(annotation));
        const PDFDictionary* appearanceDictionary = dictionary ? currentDocument.getDictionaryFromObject(dictionary->get("AP")) : nullptr;
        const PDFObject appearance = appearanceDictionary ? currentDocument.getObject(appearanceDictionary->get("N")) : PDFObject();
        return appearance.isStream() ? currentDocument.getDecodedStream(appearance.getStream()) : QByteArray();
    };

    for (size_t i = 0; i < oldAnnotations.size(); ++i)
    {
        const PDFAnnotationPtr oldAnnotation = PDFAnnotation::parse(&fixture.document->getStorage(), oldAnnotations[i]);
        const PDFAnnotationPtr newAnnotation = PDFAnnotation::parse(&reopened.getStorage(), newAnnotations[i]);
        QVERIFY(oldAnnotation && newAnnotation);
        QCOMPARE(newAnnotation->getType(), oldAnnotation->getType());
        QCOMPARE(newAnnotation->getContents(), oldAnnotation->getContents());

        const QRectF oldRectangle = oldAnnotation->getRectangle();
        const QRectF newRectangle = newAnnotation->getRectangle();
        QVERIFY(QLineF(oldRectangle.topLeft(), newRectangle.topLeft()).length() < 0.01);
        QVERIFY(QLineF(oldRectangle.bottomRight(), newRectangle.bottomRight()).length() < 0.01);

        const std::vector<QPointF> oldPoints = PDFAnnotationManipulator::getEditablePoints(oldAnnotation.data()).points;
        const std::vector<QPointF> newPoints = PDFAnnotationManipulator::getEditablePoints(newAnnotation.data()).points;
        QCOMPARE(newPoints.size(), oldPoints.size());
        for (size_t j = 0; j < oldPoints.size(); ++j)
        {
            QVERIFY(QLineF(oldPoints[j], newPoints[j]).length() < 0.01);
        }

        QCOMPARE(getAppearance(reopened, newAnnotations[i]), getAppearance(*fixture.document, oldAnnotations[i]));
        hasAppearance = hasAppearance || !getAppearance(reopened, newAnnotations[i]).isEmpty();
    }
    QVERIFY(hasAppearance);

    // The edited annotations are there
    const PDFAnnotationPtr reopenedPolygon = PDFAnnotation::parse(&reopened.getStorage(), newAnnotations.front());
    QVERIFY(QLineF(reopenedPolygon->getRectangle().normalized().topLeft(), QPointF(40, 40)).length() < 0.01);
    QVERIFY(QLineF(reopenedPolygon->getRectangle().normalized().bottomRight(), QPointF(190, 180)).length() < 0.01);
}

void AnnotationIntegrationTest::fillOfSelectedAnnotations()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(20, 20, 40, 40), 1.0, QColor(), Qt::red, "Title", QString(), QString());
    const PDFObjectReference circle = builder.createAnnotationCircle(page, QRectF(80, 20, 40, 40), 1.0, QColor(), Qt::blue, "Title", QString(), QString());
    const QPolygonF triangle({ QPointF(20, 100), QPointF(60, 100), QPointF(40, 140) });
    const PDFObjectReference polygon = builder.createAnnotationPolygon(page, triangle, 1.0, QColor(), Qt::red, "Title", QString(), QString());
    const PDFObjectReference ink = builder.createAnnotationInk(page, triangle.translated(60, 0), 1.0, Qt::blue, "Title", QString(), QString());
    const PDFObjectReference highlighter = builder.createAnnotationInk(page, triangle.translated(120, 0), 5.0, Qt::yellow, "Title", QString(), QString());
    builder.setAnnotationBlendMode(highlighter, BlendMode::Multiply);
    const PDFObjectReference line = builder.createAnnotationLine(page, QRectF(20, 200, 60, 1), QPointF(20, 200), QPointF(80, 200), 1.0, QColor(), Qt::red, "Title", QString(), QString(), AnnotationLineEnding::None, AnnotationLineEnding::None);
    IntegrationFixture fixture(builder.build());

    pdfviewer::PDFAnnotationStyleToolBar toolBar(nullptr);
    toolBar.setAnnotationManager(&fixture.annotations);
    toolBar.show();
    QVERIFY(QTest::qWaitForWindowExposed(&toolBar));
    QAction* fill = toolBar.findChild<QAction*>("actionStyleFill");
    QAction* yellow = toolBar.findChild<QAction*>("actionStyleColor9");
    QVERIFY(fill && yellow);

    auto numbers = [&fixture](PDFObjectReference annotation, const char* key)
    {
        PDFDocumentDataLoaderDecorator loader(fixture.document.data());
        return loader.readNumberArrayFromDictionary(fixture.document->getDictionaryFromObject(fixture.document->getObjectByReference(annotation)), key);
    };
    auto isColor = [](const std::vector<PDFReal>& numbers, QColor color)
    {
        return numbers.size() == 3 && qAbs(numbers[0] - color.redF()) < 0.01 && qAbs(numbers[1] - color.greenF()) < 0.01 && qAbs(numbers[2] - color.blueF()) < 0.01;
    };

    // Nothing selected, or nothing to fill
    QVERIFY(!fill->isEnabled());
    fixture.annotations.setSelectedAnnotations({ line, highlighter });
    QVERIFY(!fill->isEnabled());

    // Ctrl + click: the shapes are filled, the other annotations and the strokes are kept
    const std::vector<PDFObjectReference> shapes = { square, circle, polygon, ink };
    fixture.annotations.setSelectedAnnotations({ square, circle, polygon, ink, highlighter, line });
    QVERIFY(fill->isEnabled());
    QVERIFY(!fill->isChecked());
    QToolButton* yellowButton = qobject_cast<QToolButton*>(toolBar.widgetForAction(yellow));
    QTest::mouseClick(yellowButton, Qt::LeftButton, Qt::ControlModifier);
    for (const PDFObjectReference& shape : shapes)
    {
        QVERIFY(isColor(numbers(shape, "IC"), QColor(255, 255, 0)));
    }
    QVERIFY(isColor(numbers(square, "C"), Qt::red));
    QVERIFY(isColor(numbers(circle, "C"), Qt::blue));
    QVERIFY(numbers(highlighter, "IC").empty());
    QVERIFY(numbers(line, "IC").empty() || !isColor(numbers(line, "IC"), QColor(255, 255, 0)));
    QVERIFY(fill->isChecked());

    // One undo step, the button follows
    fixture.undoRedo.doUndo();
    QVERIFY(numbers(square, "IC").empty());
    QVERIFY(numbers(ink, "IC").empty());
    QVERIFY(!fill->isChecked());
    QVERIFY(fill->isEnabled());

    // Fill button: the tint of the stroke of each annotation, then no fill
    fill->trigger();
    QVERIFY(isColor(numbers(square, "IC"), pdfviewer::PDFAnnotationStyleToolBar::getFillColor(Qt::red)));
    QVERIFY(isColor(numbers(circle, "IC"), pdfviewer::PDFAnnotationStyleToolBar::getFillColor(Qt::blue)));
    QVERIFY(fill->isChecked());
    fill->trigger();
    for (const PDFObjectReference& shape : shapes)
    {
        QVERIFY(numbers(shape, "IC").empty());
    }
    QVERIFY(!fill->isChecked());

    // Partly filled: not checked
    fixture.annotations.setSelectedAnnotations({ square });
    fill->trigger();
    QVERIFY(fill->isChecked());
    fixture.annotations.setSelectedAnnotations({ square, circle });
    QVERIFY(!fill->isChecked());

    // Nothing to fill: Ctrl + click changes the color of the line
    fixture.annotations.setSelectedAnnotations({ line });
    QTest::mouseClick(yellowButton, Qt::LeftButton, Qt::ControlModifier);
    QVERIFY(isColor(numbers(line, "C"), QColor(255, 255, 0)));
}

void AnnotationIntegrationTest::backgroundOfInlineText()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    PDFFreeTextStyle style;
    style.textColor = Qt::red;
    const PDFObjectReference transparent = builder.createAnnotationFreeText(page, QRectF(20, 20, 100, 30), "Title", QString(), "Text", style, false);
    style.backgroundColor = Qt::yellow;
    const PDFObjectReference yellow = builder.createAnnotationFreeText(page, QRectF(20, 100, 100, 30), "Title", QString(), "Text", style, false);
    IntegrationFixture fixture(builder.build());

    auto fillColor = [&fixture](PDFObjectReference annotation)
    {
        const PDFAnnotationPtr parsed = PDFAnnotation::parse(&fixture.document->getStorage(), annotation);
        const PDFFreeTextAnnotation* freeText = dynamic_cast<const PDFFreeTextAnnotation*>(parsed.data());
        return freeText ? PDFAnnotation::getFillColorFromAnnotationColor(freeText->getInteriorColor(), 1.0) : QColor();
    };

    // The background is the interior color
    QVERIFY(!fillColor(transparent).isValid());
    QCOMPARE(fillColor(yellow).rgb(), QColor(Qt::yellow).rgb());

    pdfviewer::PDFAnnotationStyleToolBar toolBar(nullptr);
    toolBar.setAnnotationManager(&fixture.annotations);
    QAction* fill = toolBar.findChild<QAction*>("actionStyleFill");

    // The fill button turns the background of the selected inline text on (white) and off (transparent)
    fixture.annotations.setSelectedAnnotations({ transparent });
    QVERIFY(fill->isEnabled());
    QVERIFY(!fill->isChecked());
    fill->trigger();
    QCOMPARE(fillColor(transparent).rgb(), QColor(Qt::white).rgb());
    QVERIFY(fill->isChecked());

    fixture.annotations.setSelectedAnnotations({ yellow });
    QVERIFY(fill->isChecked());
    fill->trigger();
    QVERIFY(!fillColor(yellow).isValid());

    // The alignment button changes the alignment of the selected inline text
    QAction* alignment = toolBar.findChild<QAction*>("actionStyleAlignment");
    QAction* right = toolBar.findChild<QAction*>("actionStyleAlignRight");
    QVERIFY(alignment && right);
    QVERIFY(alignment->isEnabled());
    QVERIFY(toolBar.findChild<QAction*>("actionStyleAlignLeft")->isChecked());
    right->trigger();
    const PDFAnnotationPtr aligned = PDFAnnotation::parse(&fixture.document->getStorage(), yellow);
    QCOMPARE(dynamic_cast<const PDFFreeTextAnnotation*>(aligned.data())->getJustification(), PDFFreeTextAnnotation::Justification::Right);
    QVERIFY(right->isChecked());

    // The color of the text is not changed
    const PDFDictionary* dictionary = fixture.document->getDictionaryFromObject(fixture.document->getObjectByReference(yellow));
    QCOMPARE(PDFDocumentBuilder::getDefaultFreeTextAppearance(dictionary).getFontColor().rgb(), QColor(Qt::red).rgb());
}

void AnnotationIntegrationTest::styleOfSelectedInlineTextIsRemembered()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    PDFFreeTextStyle style;
    style.backgroundColor = Qt::white;
    const PDFObjectReference text = builder.createAnnotationFreeText(page, QRectF(20, 20, 100, 30), "Title", QString(), "Text", style, false);
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(20, 100, 40, 40), 1.0, QColor(), Qt::blue, "Title", QString(), QString());
    IntegrationFixture fixture(builder.build());

    const QString styleId = PDFAnnotationStyleSettings::STYLE_INLINE_TEXT;
    PDFAnnotationStyleSettings::setStyle(styleId, PDFCreateFreeTextTool::createDefaultStyle());
    auto storedStyle = [&styleId]() { return PDFAnnotationStyleSettings::getStyle(styleId, PDFCreateFreeTextTool::createDefaultStyle()); };

    pdfviewer::PDFAnnotationStyleToolBar toolBar(nullptr);
    toolBar.setAnnotationManager(&fixture.annotations);
    toolBar.show();

    // A plain click (an earlier Ctrl + click of a test leaves the modifier in QGuiApplication)
    auto clickRed = [&toolBar]()
    {
        QTest::mouseClick(toolBar.widgetForAction(toolBar.findChild<QAction*>("actionStyleColor6")), Qt::LeftButton, Qt::NoModifier);
    };

    // A change of another annotation is not the style of the inline text
    fixture.annotations.setSelectedAnnotations({ square });
    clickRed();
    QCOMPARE(storedStyle(), PDFCreateFreeTextTool::createDefaultStyle());

    // The changes of the selected inline text (text color, background, alignment) are the
    // style of the next inline text
    fixture.annotations.setSelectedAnnotations({ text });
    clickRed();
    QCOMPARE(storedStyle().strokeColor, QColor(255, 0, 0));
    QVERIFY(storedStyle().fillColor.isValid());
    toolBar.findChild<QAction*>("actionStyleFill")->trigger();
    QVERIFY(!storedStyle().fillColor.isValid());
    toolBar.findChild<QAction*>("actionStyleAlignRight")->trigger();
    QCOMPARE(storedStyle().textAlignment, int(Qt::AlignRight));

    // The style manager of the tool takes it when the tool is chosen
    fixture.annotations.clearSelection();
    PDFAnnotationStyleManager manager(nullptr, PDFAnnotationStyleManager::StrokeColor | PDFAnnotationStyleManager::FillColor | PDFAnnotationStyleManager::Font,
                                      PDFCreateFreeTextTool::createDefaultStyle(), styleId);
    manager.activateStyle();
    QCOMPARE(manager.getStyle().strokeColor, QColor(255, 0, 0));
    QVERIFY(!manager.getStyle().fillColor.isValid());
    QCOMPARE(manager.getStyle().textAlignment, int(Qt::AlignRight));
    manager.deactivateStyle();
}

void AnnotationIntegrationTest::verticalTextOfSelectedInlineText()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference text = builder.createAnnotationFreeText(page, QRectF(20, 20, 100, 30), "Title", QString(), "MOTS", PDFFreeTextStyle(), false);
    IntegrationFixture fixture(builder.build());
    PDFAnnotationStyleSettings::setStyle(PDFAnnotationStyleSettings::STYLE_INLINE_TEXT, PDFCreateFreeTextTool::createDefaultStyle());

    auto freeText = [&fixture, text]() { return PDFAnnotation::parse(&fixture.document->getStorage(), text); };
    auto isVertical = [&freeText]() { const PDFAnnotationPtr annotation = freeText(); return static_cast<const PDFFreeTextAnnotation*>(annotation.data())->isVertical(); };
    auto storedVertical = []() { return PDFAnnotationStyleSettings::getStyle(PDFAnnotationStyleSettings::STYLE_INLINE_TEXT, PDFCreateFreeTextTool::createDefaultStyle()).verticalText; };

    pdfviewer::PDFAnnotationStyleToolBar toolBar(nullptr);
    toolBar.setAnnotationManager(&fixture.annotations);
    QAction* vertical = toolBar.findChild<QAction*>("actionStyleVerticalText");
    QAction* left = toolBar.findChild<QAction*>("actionStyleAlignLeft");
    QVERIFY(vertical && left);

    // The entry of the alignment menu makes the selected text vertical, the box fits the letters
    fixture.annotations.setSelectedAnnotations({ text });
    QVERIFY(!vertical->isChecked());
    QVERIFY(left->isChecked());
    vertical->trigger();
    QVERIFY(isVertical());
    QCOMPARE(freeText()->getContents(), QString("M\nO\nT\nS"));
    const QRectF rectangle = PDFAnnotationManipulator::getFreeTextRectangle(&fixture.document->getStorage(), text).normalized();
    QVERIFY(rectangle.height() > 2.0 * rectangle.width());
    QVERIFY(vertical->isChecked());
    QVERIFY(!left->isChecked());
    QVERIFY(storedVertical());

    // An alignment makes it horizontal again
    left->trigger();
    QVERIFY(!isVertical());
    QCOMPARE(freeText()->getContents(), QString("MOTS"));
    QCOMPARE(static_cast<const PDFFreeTextAnnotation*>(freeText().data())->getJustification(), PDFFreeTextAnnotation::Justification::Left);
    QVERIFY(!vertical->isChecked());
    QVERIFY(left->isChecked());
    QVERIFY(!storedVertical());

    // Both are one change of the document
    QVERIFY(fixture.undoRedo.canUndo());
    fixture.undoRedo.doUndo();
    QVERIFY(isVertical());
}

void AnnotationIntegrationTest::lineStyleOfSelectedStrokes()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference ink = builder.createAnnotationInk(page, QPolygonF({ QPointF(20, 20), QPointF(120, 40) }), 2.0, Qt::blue, "Title", QString(), QString());
    const PDFObjectReference square = builder.createAnnotationSquare(page, QRectF(150, 150, 40, 40), 1.0, QColor(), Qt::red, "Title", QString(), QString());
    const PDFObjectReference highlighter = builder.createAnnotationInk(page, QPolygonF({ QPointF(20, 200), QPointF(120, 200) }), 8.0, Qt::yellow, "Title", QString(), QString());
    builder.setAnnotationBlendMode(highlighter, BlendMode::Multiply);
    IntegrationFixture fixture(builder.build());

    auto border = [&fixture](PDFObjectReference annotation)
    {
        return PDFAnnotation::parse(&fixture.document->getStorage(), annotation)->getBorder();
    };

    pdfviewer::PDFAnnotationStyleToolBar toolBar(nullptr);
    toolBar.setAnnotationManager(&fixture.annotations);
    QAction* lineStyle = toolBar.findChild<QAction*>("actionStyleLineStyle");
    QAction* dashed = toolBar.findChild<QAction*>("actionStyleLineDashed");
    QVERIFY(lineStyle && dashed);

    // The highlighter has no line style
    fixture.annotations.setSelectedAnnotations({ highlighter });
    QVERIFY(!lineStyle->isEnabled());

    // The stroke and the rectangle become dashed (the pattern of their width), the
    // button shows it
    fixture.annotations.setSelectedAnnotations({ ink, square, highlighter });
    QVERIFY(lineStyle->isEnabled());
    QVERIFY(toolBar.findChild<QAction*>("actionStyleLineSolid")->isChecked());
    dashed->trigger();
    QCOMPARE(border(ink).getLineStyle(), PDFAnnotationBorder::LineStyle::Dashed);
    QVERIFY(border(ink).getDashPattern() == PDFAnnotationBorder::createDashPattern(PDFAnnotationBorder::LineStyle::Dashed, 2.0));
    QCOMPARE(border(ink).getWidth(), 2.0);
    QCOMPARE(border(square).getLineStyle(), PDFAnnotationBorder::LineStyle::Dashed);
    QVERIFY(border(highlighter).getDashPattern().empty());
    QVERIFY(dashed->isChecked());

    // A new width keeps the line style, the dash pattern follows the width
    fixture.annotations.setSelectedAnnotations({ ink });
    toolBar.applyPenWidth(4.0);
    QCOMPARE(border(ink).getWidth(), 4.0);
    QVERIFY(border(ink).getDashPattern() == PDFAnnotationBorder::createDashPattern(PDFAnnotationBorder::LineStyle::Dashed, 4.0));

    // Back to a solid line
    toolBar.applyLineStyle(PDFAnnotationBorder::LineStyle::Solid);
    QVERIFY(border(ink).getDashPattern().empty());
    QCOMPARE(border(ink).getWidth(), 4.0);
}

void AnnotationIntegrationTest::dashedStrokeIsDrawnByRenderers()
{
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    const PDFObjectReference ink = builder.createAnnotationInk(page, QPolygonF({ QPointF(20, 200), QPointF(120, 200), QPointF(220, 200) }), 3.0, Qt::blue, "Title", QString(), QString());
    builder.setAnnotationLineStyle(ink, PDFAnnotationBorder::LineStyle::Dashed);
    IntegrationFixture fixture(builder.build());

    // The renderer draws the annotations with the optional content of the document
    fixture.document.reset(new PDFDocument(*fixture.document));
    PDFOptionalContentActivity activity(fixture.document.data(), OCUsage::View, nullptr);
    fixture.apply(PDFModifiedDocument(fixture.document, &activity));
    fixture.widget.show();
    QVERIFY(QTest::qWaitForWindowExposed(&fixture.widget));

    // Count of the blue dashes along the middle of the stroke (the line is 200 points
    // long, a dash and a gap are 9 points long each: about 11 dashes)
    auto countDashes = [&fixture]()
    {
        const QTransform matrix = fixture.widget.getDrawWidgetProxy()->getSnapshot().items.front().pageToDeviceMatrix;
        const QImage image = fixture.widget.getDrawWidget()->getWidget()->grab().toImage();
        const int y = matrix.map(QPointF(0, 200)).toPoint().y();
        int dashes = 0;
        bool isInDash = false;
        for (int x = matrix.map(QPointF(25, 200)).toPoint().x(); x < matrix.map(QPointF(215, 200)).toPoint().x(); ++x)
        {
            const QColor color = image.pixelColor(x, y);
            const bool isBlue = color.blue() > 200 && color.red() < 100;
            dashes += (isBlue && !isInDash) ? 1 : 0;
            isInDash = isBlue;
        }
        return dashes;
    };

    // QPainter and Blend2D (the dash pattern of a pen is in units of its width)
    QTRY_VERIFY(countDashes() >= 8);
    fixture.widget.updateRenderer(RendererEngine::Blend2D_SingleThread);
    QTRY_VERIFY(countDashes() >= 8);
    QVERIFY(countDashes() <= 14);
}

void AnnotationIntegrationTest::filledPolylineIsFilled()
{
    // A polyline (open triangle) filled in green, a polyline without fill
    PDFDocumentBuilder builder;
    const PDFObjectReference page = builder.appendPage(QRectF(0, 0, 300, 300));
    builder.createAnnotationPolyline(page, QPolygonF({ QPointF(20, 20), QPointF(120, 20), QPointF(70, 120) }), 2.0, Qt::green, Qt::black,
                                     "Title", QString(), QString(), AnnotationLineEnding::None, AnnotationLineEnding::None);
    builder.createAnnotationPolyline(page, QPolygonF({ QPointF(150, 20), QPointF(250, 20), QPointF(200, 120) }), 2.0, QColor(), Qt::black,
                                     "Title", QString(), QString(), AnnotationLineEnding::None, AnnotationLineEnding::None);
    IntegrationFixture fixture(builder.build());
    fixture.document.reset(new PDFDocument(*fixture.document));
    PDFOptionalContentActivity activity(fixture.document.data(), OCUsage::View, nullptr);
    fixture.apply(PDFModifiedDocument(fixture.document, &activity));
    fixture.widget.show();
    QVERIFY(QTest::qWaitForWindowExposed(&fixture.widget));

    auto pixel = [&fixture](QPointF pagePoint)
    {
        const QTransform matrix = fixture.widget.getDrawWidgetProxy()->getSnapshot().items.front().pageToDeviceMatrix;
        const QImage image = fixture.widget.getDrawWidget()->getWidget()->grab().toImage();
        return image.pixelColor(matrix.map(pagePoint).toPoint());
    };
    auto isGreen = [](const QColor& color) { return color.green() > 150 && color.red() < 100 && color.blue() < 100; };

    // The interior is filled (the polygon is closed by an invisible edge), the polyline
    // without fill is not; the invisible edge is not drawn
    QTRY_VERIFY(isGreen(pixel(QPointF(70, 50))));
    QVERIFY(!isGreen(pixel(QPointF(200, 50))));
    QVERIFY(pixel(QPointF(200, 50)).lightness() > 200);
    QVERIFY(pixel(QPointF(250, 20)).lightness() < 128);
    QVERIFY(pixel(QPointF(175, 70)).lightness() > 200);
}

QTEST_MAIN(AnnotationIntegrationTest)

#include "tst_annotationintegrationtest.moc"
