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

// Tests of the Predictive Text plugin in a real text editor: the list of
// suggestions, its keys, and the keys left to the editor.

#include "predictivetextcontroller.h"
#include "predictivetextpopup.h"
#include "predictivetextservice.h"
#include "predictivetextsettings.h"
#include "predictivetextsettingsdialog.h"

#include "pdfdocumentbuilder.h"
#include "pdfdocumentwriter.h"
#include "pdfdrawspacecontroller.h"
#include "pdfdrawwidget.h"
#include "pdfeditormainwindow.h"
#include "pdfprogramcontroller.h"
#include "pdfwidgetannotation.h"

#include <QApplication>
#include <QComboBox>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QSpinBox>
#include <QMainWindow>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTextEdit>
#include <QtTest>

using pdfplugin::PredictiveTextController;
using pdfplugin::PredictiveTextPopup;
using pdfplugin::PredictiveTextService;
using pdfplugin::PredictiveTextSettings;
using pdfplugin::PredictiveTextSettingsDialog;

/// Event filter of the editor, as the annotation manager installs it for an
/// inline text: Esc validates the text (and ends the editing)
class InlineTextFilter : public QObject
{
public:
    using QObject::QObject;

    int escapeCount = 0;
    int focusOutCount = 0;

protected:
    virtual bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::ShortcutOverride && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape)
        {
            event->accept();
            return true;
        }
        if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape)
        {
            ++escapeCount;
            return true;
        }
        if (event->type() == QEvent::FocusOut)
        {
            ++focusOutCount;
        }
        return QObject::eventFilter(watched, event);
    }
};

class PredictiveTextEditorTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void listShownWhileTyping();
    void enterAcceptsWithoutNewLine();
    void escapeClosesOnlyTheList();
    void arrowsMoveTheHighlight();
    void altDigitPicks();
    void tabIsLeftToTheEditor();
    void mouseClickPicks();
    void typographicApostropheKept();
    void noListInTheMiddleOfAWord();
    void noListWhenTheEditorRefuses();
    void noListWhenDisabled();
    void wordListLoadedLater();
    void realInlineTextEditor();
    void settingsLoadSaveAndRanges();
    void settingsDialog();
    void settingsApplied();

private:
    PredictiveTextController* controller() const;
    PredictiveTextPopup* popup() const;
    void type(const QString& text);

    QTemporaryDir m_settingsDirectory;
    QMainWindow* m_window = nullptr;
    QTextEdit* m_editor = nullptr;
    InlineTextFilter* m_filter = nullptr;
    PredictiveTextService* m_service = nullptr;
};

void PredictiveTextEditorTest::initTestCase()
{
    // Separate settings (the main window of realInlineTextEditor reads them), no plugin
    QVERIFY(m_settingsDirectory.isValid());
    QCoreApplication::setOrganizationName("inkpage-unittests");
    QCoreApplication::setApplicationName("UnitTestsPredictiveTextEditor");
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDirectory.path());
    QSettings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(), QCoreApplication::applicationName()).setValue("Plugins/EnabledPlugins", QStringList());

    m_window = new QMainWindow();
    m_window->resize(600, 400);
    m_window->show();
    m_window->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_window));

    m_service = new PredictiveTextService(QStringLiteral(PREDICTIVE_TEXT_DATA_DIR), this);
    m_service->setLanguage("fr_FR");
    QSignalSpy loaded(m_service, &PredictiveTextService::wordListLoaded);
    m_service->setEnabled(true);
    QVERIFY(loaded.wait(30000));
    QVERIFY(m_service->getEngine().isLoaded("fr_FR"));
}

void PredictiveTextEditorTest::init()
{
    // As an inline text: the manager installs its filter, then gives the focus
    m_editor = new QTextEdit(m_window);
    m_editor->setAcceptRichText(false);
    m_editor->setProperty(PredictiveTextService::EDITOR_PROPERTY, true);
    m_window->setCentralWidget(m_editor);
    m_filter = new InlineTextFilter(m_editor);
    m_editor->installEventFilter(m_filter);
    m_window->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
    m_editor->setFocus(Qt::OtherFocusReason);
    QTRY_VERIFY(m_editor->hasFocus());
    QVERIFY(controller());
}

void PredictiveTextEditorTest::cleanup()
{
    delete m_editor;
    m_editor = nullptr;
    m_filter = nullptr;
    m_service->setEnabled(true);
}

static PredictiveTextSettings frenchSettings()
{
    PredictiveTextSettings settings;
    settings.enabled = true;
    settings.language = "fr_FR";
    return settings;
}

PredictiveTextController* PredictiveTextEditorTest::controller() const
{
    return m_editor->findChild<PredictiveTextController*>(QString(), Qt::FindDirectChildrenOnly);
}

PredictiveTextPopup* PredictiveTextEditorTest::popup() const
{
    return m_window->findChild<PredictiveTextPopup*>();
}

void PredictiveTextEditorTest::type(const QString& text)
{
    // QTest::keyClicks accepts only ASCII characters
    for (const QChar character : text)
    {
        if (character.unicode() < 0x80)
        {
            QTest::keyClick(m_editor, character.toLatin1());
        }
        else
        {
            QTest::sendKeyEvent(QTest::Click, m_editor, Qt::Key_unknown, QString(character), Qt::NoModifier);
        }
    }
}

void PredictiveTextEditorTest::listShownWhileTyping()
{
    type("je ma");
    QVERIFY(!controller()->isPopupVisible()); // two letters only

    type("ng");
    QVERIFY(controller()->isPopupVisible());
    QCOMPARE(controller()->getHighlightedWord(), QString("mange"));
    QCOMPARE(controller()->getWords().size(), 30);
    QVERIFY(popup()->height() < popup()->sizeHintForRow(0) * 8); // 6 visible rows

    // The editor keeps the focus, the list is under the word
    QCOMPARE(QApplication::focusWidget(), m_editor);
    QCOMPARE(m_filter->focusOutCount, 0);
    const QPoint cursor = m_editor->viewport()->mapTo(m_window, m_editor->cursorRect().bottomLeft());
    QVERIFY(popup()->y() >= cursor.y() - 1);

    type(" ");
    QVERIFY(!controller()->isPopupVisible());
}

void PredictiveTextEditorTest::enterAcceptsWithoutNewLine()
{
    type("nous mang");
    QCOMPARE(controller()->getHighlightedWord(), QString("mangeons"));

    QTest::keyClick(m_editor, Qt::Key_Return);
    QCOMPARE(m_editor->toPlainText(), QString("nous mangeons"));
    QVERIFY(!controller()->isPopupVisible());
    QCOMPARE(m_editor->textCursor().position(), 13);

    // Without the list, Enter is a new line
    QTest::keyClick(m_editor, Qt::Key_Return);
    QCOMPARE(m_editor->toPlainText(), QString("nous mangeons\n"));

    // Undo removes the new line, then the accepted letters only
    m_editor->undo();
    QCOMPARE(m_editor->toPlainText(), QString("nous mangeons"));
    m_editor->undo();
    QCOMPARE(m_editor->toPlainText(), QString("nous mang"));
}

void PredictiveTextEditorTest::escapeClosesOnlyTheList()
{
    type("prédi");
    QVERIFY(controller()->isPopupVisible());

    QTest::keyClick(m_editor, Qt::Key_Escape);
    QVERIFY(!controller()->isPopupVisible());
    QCOMPARE(m_filter->escapeCount, 0); // the editing goes on
    QCOMPARE(m_editor->toPlainText(), QString("prédi"));

    QTest::keyClick(m_editor, Qt::Key_Escape);
    QCOMPARE(m_filter->escapeCount, 1); // the second Esc validates the text
}

void PredictiveTextEditorTest::arrowsMoveTheHighlight()
{
    type("je mang");
    const QStringList words = controller()->getWords();

    QTest::keyClick(m_editor, Qt::Key_Down);
    QCOMPARE(controller()->getHighlightedWord(), words[1]);
    QTest::keyClick(m_editor, Qt::Key_Up);
    QTest::keyClick(m_editor, Qt::Key_Up);
    QCOMPARE(controller()->getHighlightedWord(), words.last()); // wraps around
    QTest::keyClick(m_editor, Qt::Key_PageDown); // stops at the end
    QCOMPARE(controller()->getHighlightedWord(), words.last());
    QTest::keyClick(m_editor, Qt::Key_PageUp);
    QCOMPARE(controller()->getHighlightedWord(), words[words.size() - 1 - 6]);

    // The cursor did not move
    QCOMPARE(m_editor->toPlainText(), QString("je mang"));
    QCOMPARE(m_editor->textCursor().position(), 7);

    QTest::keyClick(m_editor, Qt::Key_Return);
    QCOMPARE(m_editor->toPlainText(), "je " + words[words.size() - 1 - 6]);
}

void PredictiveTextEditorTest::altDigitPicks()
{
    type("je mang");
    const QString second = controller()->getWords().value(1);
    QTest::keyClick(m_editor, Qt::Key_2, Qt::AltModifier);
    QCOMPARE(m_editor->toPlainText(), "je " + second);
    QVERIFY(!controller()->isPopupVisible());
}

void PredictiveTextEditorTest::tabIsLeftToTheEditor()
{
    // Enter only accepts (the default): Tab closes the list and reaches the editor
    type("prédi");
    QTest::keyClick(m_editor, Qt::Key_Tab);
    QCOMPARE(m_editor->toPlainText(), QString("prédi\t"));
    QVERIFY(!controller()->isPopupVisible());
}

void PredictiveTextEditorTest::mouseClickPicks()
{
    type("je mang");
    const QString third = controller()->getWords().value(2);
    PredictiveTextPopup* list = popup();
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, list->visualItemRect(list->item(2)).center());
    QCOMPARE(m_editor->toPlainText(), "je " + third);
    QCOMPARE(QApplication::focusWidget(), m_editor);
    QCOMPARE(m_filter->focusOutCount, 0);
}

void PredictiveTextEditorTest::typographicApostropheKept()
{
    type(QStringLiteral("c’est l’arb"));
    QCOMPARE(controller()->getHighlightedWord(), QStringLiteral("l’arbre"));
    QTest::keyClick(m_editor, Qt::Key_Return);
    QCOMPARE(m_editor->toPlainText(), QStringLiteral("c’est l’arbre"));
}

void PredictiveTextEditorTest::noListInTheMiddleOfAWord()
{
    type("prédire");
    QTest::keyClick(m_editor, Qt::Key_Left);
    QTest::keyClick(m_editor, Qt::Key_Left);
    QVERIFY(!controller()->isPopupVisible());
    type("x");
    QVERIFY(!controller()->isPopupVisible());
}

void PredictiveTextEditorTest::noListWhenTheEditorRefuses()
{
    // A vertical inline text: the property is false
    m_editor->setProperty(PredictiveTextService::EDITOR_PROPERTY, false);
    type("prédi");
    QVERIFY(!controller() || !controller()->isPopupVisible());
}

void PredictiveTextEditorTest::noListWhenDisabled()
{
    m_service->setEnabled(false);
    QVERIFY(!controller()); // removed
    type("prédi");
    QVERIFY(!popup() || !popup()->isVisible());

    // Enabled again: the editor with the focus gets a controller at once
    m_service->setEnabled(true);
    QVERIFY(controller());
    type("c");
    QVERIFY(controller()->isPopupVisible());
}

void PredictiveTextEditorTest::wordListLoadedLater()
{
    // English is not loaded yet: the words come when its word list is loaded
    m_service->setLanguage("en_US");
    type("tomo");
    QVERIFY(!controller()->isPopupVisible());
    QTRY_VERIFY_WITH_TIMEOUT(controller()->isPopupVisible(), 30000);
    QCOMPARE(controller()->getHighlightedWord(), QString("tomogram"));
    m_service->setLanguage("fr_FR");
}

void PredictiveTextEditorTest::realInlineTextEditor()
{
    // The editor of a new inline text of the main window, with the event filter of
    // the annotation manager (Esc validates the text, a lost focus too)
    QTemporaryDir directory;
    const QString fileName = directory.filePath("page.pdf");
    {
        pdf::PDFDocumentBuilder builder;
        builder.appendPage(QRectF(0, 0, 595, 842));
        const pdf::PDFDocument document = builder.build();
        pdf::PDFDocumentWriter writer(nullptr);
        QVERIFY(writer.write(fileName, &document, false));
    }

    pdfviewer::PDFEditorMainWindow window;
    window.resize(1000, 800);
    window.show();
    window.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    pdfviewer::PDFProgramController* programController = window.getProgramController();
    programController->openDocument(fileName);
    QTRY_VERIFY(programController->getDocument());

    pdf::PDFWidgetAnnotationManager* annotationManager = programController->getPdfWidget()->getDrawWidgetProxy()->getAnnotationManager();
    QAction* inlineText = window.findChild<QAction*>("actionInlineText");
    QVERIFY(inlineText);
    inlineText->trigger();

    QWidget* pageWidget = programController->getPdfWidget()->getDrawWidget()->getWidget();
    const QPoint start = pageWidget->rect().center() - QPoint(60, 20);
    const QPoint end = pageWidget->rect().center() + QPoint(60, 20);
    QTest::mouseMove(pageWidget, start);
    QTest::mousePress(pageWidget, Qt::LeftButton, Qt::NoModifier, start);
    QTest::mouseMove(pageWidget, end);
    QTest::mouseRelease(pageWidget, Qt::LeftButton, Qt::NoModifier, end);
    QTest::mousePress(pageWidget, Qt::LeftButton, Qt::NoModifier, end);
    QTest::mouseRelease(pageWidget, Qt::LeftButton, Qt::NoModifier, end);
    QTRY_VERIFY(annotationManager->isInlineTextEditing());
    QTextEdit* editor = annotationManager->getInlineTextEditor();
    QTRY_VERIFY(editor->hasFocus());
    QCOMPARE(editor->property(PredictiveTextService::EDITOR_PROPERTY), QVariant(true));

    PredictiveTextController* inlineController = editor->findChild<PredictiveTextController*>(QString(), Qt::FindDirectChildrenOnly);
    QVERIFY(inlineController);

    QTest::keyClicks(editor, "je mang");
    QVERIFY(inlineController->isPopupVisible());
    QCOMPARE(inlineController->getHighlightedWord(), QString("mange"));
    PredictiveTextPopup* list = window.findChild<PredictiveTextPopup*>();
    QVERIFY(list && list->isVisible());

    // Esc closes the list, the text is still edited
    QTest::keyClick(editor, Qt::Key_Escape);
    QVERIFY(!inlineController->isPopupVisible());
    QVERIFY(annotationManager->isInlineTextEditing());

    // Enter puts the word in the text, no new line
    QTest::keyClick(editor, Qt::Key_Backspace);
    QTest::keyClicks(editor, "g");
    QVERIFY(inlineController->isPopupVisible());
    QTest::keyClick(editor, Qt::Key_Return);
    QVERIFY(annotationManager->isInlineTextEditing());
    QCOMPARE(editor->toPlainText(), QString("je mange"));

    // Without the list, Esc validates the text
    QTest::keyClick(editor, Qt::Key_Escape);
    QVERIFY(!annotationManager->isInlineTextEditing());
    QVERIFY(!list || !list->isVisible());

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

void PredictiveTextEditorTest::settingsLoadSaveAndRanges()
{
    QTemporaryDir directory;
    QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);

    // Defaults: off, language of the interface, Enter
    PredictiveTextSettings loaded;
    loaded.load(settings);
    QCOMPARE(loaded, PredictiveTextSettings());
    QVERIFY(!loaded.enabled);
    QCOMPARE(loaded.language, QString("auto"));
    QCOMPARE(loaded.acceptKeys, pdfplugin::PredictiveKeyMap::AcceptKeys::Enter);
    QVERIFY(PredictiveTextSettings::getLanguages().contains(loaded.getEffectiveLanguage()));

    PredictiveTextSettings saved;
    saved.enabled = true;
    saved.language = "en_US";
    saved.minimumLetters = 2;
    saved.visibleWords = 4;
    saved.maximumWords = 12;
    saved.acceptKeys = pdfplugin::PredictiveKeyMap::AcceptKeys::TabOrEnter;
    saved.save(settings);
    loaded.load(settings);
    QCOMPARE(loaded, saved);
    QCOMPARE(loaded.getEffectiveLanguage(), QString("en_US"));

    // Values out of range, unknown language
    settings.setValue("PredictiveText/language", "xx_XX");
    settings.setValue("PredictiveText/minimumLetters", 0);
    settings.setValue("PredictiveText/visibleWords", 20);
    settings.setValue("PredictiveText/maximumWords", 3);
    settings.setValue("PredictiveText/acceptKeys", "bogus");
    loaded.load(settings);
    QCOMPARE(loaded.language, QString("auto"));
    QCOMPARE(loaded.minimumLetters, 1);
    QCOMPARE(loaded.visibleWords, 9);
    QCOMPARE(loaded.maximumWords, 9); // at least the visible words
    QCOMPARE(loaded.acceptKeys, pdfplugin::PredictiveKeyMap::AcceptKeys::Enter);
}

void PredictiveTextEditorTest::settingsDialog()
{
    PredictiveTextSettings settings;
    settings.enabled = true;
    settings.language = "en_US";
    settings.minimumLetters = 4;
    settings.visibleWords = 5;
    settings.maximumWords = 20;
    settings.acceptKeys = pdfplugin::PredictiveKeyMap::AcceptKeys::Tab;

    PredictiveTextSettingsDialog dialog(settings, nullptr);
    QCOMPARE(dialog.getSettings(), settings);

    // The list shows at least the visible words
    QSpinBox* visibleWords = dialog.findChild<QSpinBox*>("visibleWordsSpinBox");
    QSpinBox* maximumWords = dialog.findChild<QSpinBox*>("maximumWordsSpinBox");
    QVERIFY(visibleWords && maximumWords);
    maximumWords->setValue(7);
    visibleWords->setValue(9);
    QCOMPARE(dialog.getSettings().maximumWords, 9);

    QComboBox* language = dialog.findChild<QComboBox*>("languageComboBox");
    language->setCurrentIndex(language->findData("fr_FR"));
    QCOMPARE(dialog.getSettings().language, QString("fr_FR"));

    // Restore Defaults keeps the predictions on
    QDialogButtonBox* buttonBox = dialog.findChild<QDialogButtonBox*>();
    buttonBox->button(QDialogButtonBox::RestoreDefaults)->click();
    PredictiveTextSettings expected;
    expected.enabled = true;
    QCOMPARE(dialog.getSettings(), expected);

    dialog.findChild<QCheckBox*>("enabledCheckBox")->setChecked(false);
    QVERIFY(!dialog.getSettings().enabled);
}

void PredictiveTextEditorTest::settingsApplied()
{
    PredictiveTextSettings settings = frenchSettings();
    settings.minimumLetters = 2;
    settings.visibleWords = 3;
    settings.maximumWords = 5;
    settings.acceptKeys = pdfplugin::PredictiveKeyMap::AcceptKeys::Tab;
    m_service->applySettings(settings);

    type("je ma");
    QVERIFY(controller()->isPopupVisible());
    QCOMPARE(controller()->getWords().size(), 5);
    QVERIFY(popup()->height() < popup()->sizeHintForRow(0) * 4); // 3 visible rows

    // Tab accepts, Enter is a new line
    QTest::keyClick(m_editor, Qt::Key_Tab);
    QVERIFY(!m_editor->toPlainText().contains('\t'));
    QVERIFY(m_editor->toPlainText().size() > 5);

    // Off: the controllers are removed
    settings.enabled = false;
    m_service->applySettings(settings);
    QVERIFY(!controller());

    m_service->applySettings(frenchSettings());
    QVERIFY(controller());
}

QTEST_MAIN(PredictiveTextEditorTest)

#include "tst_predictivetexteditortest.moc"
