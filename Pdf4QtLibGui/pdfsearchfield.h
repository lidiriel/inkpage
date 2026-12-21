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

#ifndef PDFSEARCHFIELD_H
#define PDFSEARCHFIELD_H

#include <QWidget>

class QAction;
class QLabel;
class QLineEdit;
class QMenu;
class QTimer;
class QToolButton;

namespace pdf
{
class PDFFindTextTool;
}

namespace pdfviewer
{

/// Search field of the menu bar: the text typed in it is searched in the document.
/// The lens at the left of the field opens a menu with the options of the search,
/// the arrows at its right go to the previous and to the next result.
class PDFSearchField : public QWidget
{
    Q_OBJECT

private:
    using BaseClass = QWidget;

public:
    explicit PDFSearchField(QWidget* parent);

    /// Sets the tool, which performs the search
    /// \param findTool Find tool
    void setFindTool(pdf::PDFFindTextTool* findTool);

    /// Adds actions to the menu of the lens. The actions Find Previous and Find Next
    /// are also used by the arrow buttons.
    /// \param actions Actions
    void addMenuActions(const QList<QAction*>& actions);

    virtual bool eventFilter(QObject* watched, QEvent* event) override;

Q_SIGNALS:
    /// The user leaves the field by the Escape key
    void leaveRequested();

private:
    static constexpr int DEFAULT_WIDTH = 220;
    static constexpr int SEARCH_DELAY_MS = 400;

    void onTextEdited();
    void onResultsChanged(int current, int count, bool isFinished);
    void search();
    void goToNextResult(bool isBackward);

    /// Creates an arrow button at the right of the field
    /// \param objectName Object name of the button
    /// \param arrowType Arrow displayed by the button
    /// \param isBackward Go to the previous result, instead of the next one
    QToolButton* createResultButton(const QString& objectName, Qt::ArrowType arrowType, bool isBackward);

    /// The button is enabled and has the help text (with the shortcut) as the action
    /// \param button Button
    /// \param action Action followed by the button
    void connectResultButton(QToolButton* button, QAction* action);

    QLineEdit* m_edit;
    QLabel* m_resultLabel;
    QToolButton* m_previousButton;
    QToolButton* m_nextButton;
    QMenu* m_menu;
    QAction* m_caseSensitiveAction;
    QAction* m_wholeWordsAction;
    QAction* m_previousAction;
    QAction* m_nextAction;
    QTimer* m_timer;
    pdf::PDFFindTextTool* m_findTool;
    QString m_searchedText;
    int m_resultCount;
};

}   // namespace pdfviewer

#endif // PDFSEARCHFIELD_H
