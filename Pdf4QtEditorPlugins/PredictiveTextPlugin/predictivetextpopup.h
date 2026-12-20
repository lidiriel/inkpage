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

#ifndef PREDICTIVETEXTPOPUP_H
#define PREDICTIVETEXTPOPUP_H

#include <QListWidget>

namespace pdfplugin
{

/// List of the suggested words, shown under the text cursor. It is a child
/// widget of the window of the editor, and it never takes the focus: the
/// editor keeps it (an inline text is validated when its editor loses the
/// focus). The keys are handled by \ref PredictiveTextController.
class PredictiveTextPopup : public QListWidget
{
    Q_OBJECT

private:
    using BaseClass = QListWidget;

public:
    explicit PredictiveTextPopup(QWidget* parent);

    /// Shows the words, the first one highlighted
    /// \param words Suggested words
    /// \param visibleRows Rows visible at once (the others are reached by scrolling)
    void setWords(const QStringList& words, int visibleRows);

    /// Places the list under the rectangle (window coordinates), or above it if
    /// there is no room below; the list is kept inside the window
    void placeAt(const QRect& anchor);

    /// Moves the highlight by rows (wraps around)
    void moveHighlight(int delta);

    /// Moves the highlight by pages (stops at the first and last rows)
    void moveHighlightByPage(int delta);

    /// Row of the highlighted word
    int getHighlightedRow() const { return currentRow(); }

    /// Row of the word shown at the given visible position (Alt+1...Alt+9)
    int getRowAtVisiblePosition(int position) const;

signals:
    /// The user clicked on a word
    void wordClicked(int row);

private:
    int m_visibleRows = 6;
};

}   // namespace pdfplugin

#endif // PREDICTIVETEXTPOPUP_H
