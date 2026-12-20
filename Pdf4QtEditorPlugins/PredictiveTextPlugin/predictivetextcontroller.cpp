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

#include "predictivetextcontroller.h"
#include "predictivetextpopup.h"
#include "predictivetextservice.h"

#include <QKeyEvent>
#include <QTextBlock>
#include <QTextEdit>

namespace pdfplugin
{

PredictiveTextController::PredictiveTextController(QTextEdit* editor, PredictiveTextService* service) :
    QObject(editor),
    m_editor(editor),
    m_service(service)
{
    connect(m_editor, &QTextEdit::textChanged, this, &PredictiveTextController::updateSuggestions);
    connect(m_editor, &QTextEdit::cursorPositionChanged, this, [this]()
    {
        // The cursor moved elsewhere (arrow keys, mouse click)
        if (isPopupVisible() && m_editor->textCursor().position() != m_position)
        {
            closePopup();
        }
    });
    connect(m_service, &PredictiveTextService::wordListLoaded, this, [this]()
    {
        // The words can be suggested for the word already typed
        if (m_editor->hasFocus())
        {
            updateSuggestions();
        }
    });
}

PredictiveTextController::~PredictiveTextController()
{
    // The list is a child of the window, not of the editor
    delete m_popup.data();
}

bool PredictiveTextController::isPopupVisible() const
{
    return m_popup && m_popup->isVisible();
}

QString PredictiveTextController::getHighlightedWord() const
{
    return isPopupVisible() ? m_words.value(m_popup->getHighlightedRow()) : QString();
}

void PredictiveTextController::updateSuggestions()
{
    if (m_isChangingText || !m_service)
    {
        return;
    }

    if (!m_service->isEnabled() || !m_editor->property(PredictiveTextService::EDITOR_PROPERTY).toBool() || m_editor->isReadOnly() || !m_editor->hasFocus())
    {
        closePopup();
        return;
    }

    // The word on the left of the cursor, when the cursor is at the end of it
    const QTextCursor cursor = m_editor->textCursor();
    const QString blockText = cursor.block().text();
    const int positionInBlock = cursor.positionInBlock();
    const QString before = blockText.left(positionInBlock);
    if (cursor.hasSelection() || before.isEmpty() || (positionInBlock < blockText.size() && PredictiveEngine::isWordCharacter(blockText.at(positionInBlock))))
    {
        closePopup();
        return;
    }

    const auto [prefix, context] = PredictiveEngine::extractContext(before);
    if (prefix.isEmpty())
    {
        closePopup();
        return;
    }

    const QString& language = m_service->getLanguage();
    const PredictiveEngine& engine = m_service->getEngine();
    if (!engine.isLoaded(language))
    {
        // The words are suggested when the word list is loaded (wordListLoaded)
        m_service->loadWordList(language);
        closePopup();
        return;
    }

    const QChar apostrophe = before.contains(QChar(0x2019)) ? QChar(0x2019) : QChar(QLatin1Char('\''));
    const QStringList words = engine.suggest(prefix, context, language, apostrophe);
    if (words.isEmpty())
    {
        closePopup();
        return;
    }

    m_words = words;
    m_prefix = prefix;
    m_position = cursor.position();

    if (!m_popup)
    {
        m_popup = new PredictiveTextPopup(m_editor->window());
        connect(m_popup, &PredictiveTextPopup::wordClicked, this, &PredictiveTextController::accept);
    }
    m_popup->setWords(m_words, m_service->getVisibleRows());
    placePopup();
}

void PredictiveTextController::placePopup()
{
    if (!m_popup)
    {
        return;
    }

    // The words are aligned with the start of the word being typed
    QTextCursor start = m_editor->textCursor();
    start.setPosition(qMax(m_position - int(m_prefix.size()), 0));
    const QRect cursorRectangle = m_editor->cursorRect(start);
    QWidget* window = m_editor->window();
    const QRect anchor(m_editor->viewport()->mapTo(window, cursorRectangle.topLeft()), cursorRectangle.size());
    m_popup->placeAt(anchor);
}

void PredictiveTextController::accept(int row)
{
    if (row < 0 || row >= m_words.size())
    {
        return;
    }

    QTextCursor cursor = m_editor->textCursor();
    const QString before = cursor.block().text().left(cursor.positionInBlock());
    if (cursor.position() != m_position || !before.endsWith(m_prefix))
    {
        // The text changed since the words were suggested
        closePopup();
        return;
    }

    // The suggestion starts with the typed letters: only its end is inserted
    const QString rest = m_words[row].mid(m_prefix.size());
    closePopup();

    // An undo step of its own: Undo removes the accepted letters, not the typed ones
    m_isChangingText = true;
    cursor.beginEditBlock();
    cursor.insertText(rest);
    cursor.endEditBlock();
    m_editor->setTextCursor(cursor);
    m_isChangingText = false;
}

void PredictiveTextController::closePopup()
{
    if (m_popup)
    {
        m_popup->hide();
    }
    m_words.clear();
    m_prefix.clear();
    m_position = -1;
}

bool PredictiveTextController::handleKey(QKeyEvent* keyEvent, bool isShortcutOverride)
{
    if (!isPopupVisible())
    {
        return false;
    }

    int key = keyEvent->key();
    if ((keyEvent->modifiers() & Qt::AltModifier) && (key < Qt::Key_1 || key > Qt::Key_9))
    {
        // Alt+1...Alt+9 by the physical key: with the French keyboard layout, the
        // key gives "&", "é"... (X11 and Wayland key codes: 10 is the key "1")
        const quint32 scanCode = keyEvent->nativeScanCode();
        if (scanCode >= 10 && scanCode <= 18)
        {
            key = Qt::Key_1 + int(scanCode - 10);
        }
    }

    const int visibleCount = qMin(int(m_words.size()), m_service ? m_service->getVisibleRows() : 6);
    const PredictiveKeyMap::AcceptKeys acceptKeys = m_service ? m_service->getAcceptKeys() : PredictiveKeyMap::AcceptKeys::Enter;
    const PredictiveKeyMap::KeyAction action = PredictiveKeyMap::actionForKey(key, keyEvent->modifiers(), keyEvent->text(), int(m_words.size()), visibleCount, true, acceptKeys);

    if (isShortcutOverride)
    {
        // A key used by the list is not a shortcut of the window
        if (action.consume)
        {
            keyEvent->accept();
        }
        return action.consume;
    }

    switch (action.action)
    {
        case PredictiveKeyMap::Action::Accept:
            accept(m_popup->getHighlightedRow());
            break;

        case PredictiveKeyMap::Action::Pick:
            accept(m_popup->getRowAtVisiblePosition(action.index));
            break;

        case PredictiveKeyMap::Action::Move:
            m_popup->moveHighlight(action.delta);
            break;

        case PredictiveKeyMap::Action::Page:
            m_popup->moveHighlightByPage(action.delta);
            break;

        case PredictiveKeyMap::Action::Close:
            closePopup();
            break;

        case PredictiveKeyMap::Action::Keep:
            break;
    }
    return action.consume;
}

bool PredictiveTextController::eventFilter(QObject* watched, QEvent* event)
{
    if (watched != m_editor)
    {
        return QObject::eventFilter(watched, event);
    }

    switch (event->type())
    {
        case QEvent::ShortcutOverride:
            return handleKey(static_cast<QKeyEvent*>(event), true);

        case QEvent::KeyPress:
            return handleKey(static_cast<QKeyEvent*>(event), false);

        case QEvent::FocusOut:
        case QEvent::Hide:
            closePopup();
            break;

        case QEvent::Move:
        case QEvent::Resize:
            if (isPopupVisible())
            {
                placePopup();
            }
            break;

        default:
            break;
    }

    return QObject::eventFilter(watched, event);
}

}   // namespace pdfplugin
