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

#ifndef PREDICTIVETEXTCONTROLLER_H
#define PREDICTIVETEXTCONTROLLER_H

#include <QObject>
#include <QPointer>
#include <QStringList>

class QKeyEvent;
class QTextEdit;

namespace pdfplugin
{

class PredictiveTextPopup;
class PredictiveTextService;

/// Predictive text of one editor: after each change of the text, the word on
/// the left of the cursor is completed by the engine and the suggestions are
/// shown in a \ref PredictiveTextPopup. While the list is shown, the event
/// filter takes the keys of the list (accept, move, pick, close).
///
/// The controller is a child of the editor, it is deleted with it.
class PredictiveTextController : public QObject
{
    Q_OBJECT

public:
    explicit PredictiveTextController(QTextEdit* editor, PredictiveTextService* service);
    virtual ~PredictiveTextController() override;

    /// True, if the list of suggestions is shown
    bool isPopupVisible() const;

    /// Suggested words (all of them, including those reached by scrolling)
    const QStringList& getWords() const { return m_words; }

    /// Highlighted word, empty if the list is not shown
    QString getHighlightedWord() const;

    /// Completes the word being typed again (after a change of the text)
    void updateSuggestions();

    /// Puts the word of the row in the text, and closes the list
    void accept(int row);

    /// Closes the list
    void closePopup();

protected:
    virtual bool eventFilter(QObject* watched, QEvent* event) override;

private:
    bool handleKey(QKeyEvent* keyEvent, bool isShortcutOverride);
    void placePopup();

    QTextEdit* m_editor;
    QPointer<PredictiveTextService> m_service;
    QPointer<PredictiveTextPopup> m_popup;
    QStringList m_words;
    QString m_prefix;     ///< Word being typed, completed by the suggestions
    int m_position = -1;  ///< Position of the cursor, for which the words are suggested
    bool m_isChangingText = false;
};

}   // namespace pdfplugin

#endif // PREDICTIVETEXTCONTROLLER_H
