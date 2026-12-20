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

#include "predictivetextpopup.h"

#include <QScrollBar>

namespace pdfplugin
{

PredictiveTextPopup::PredictiveTextPopup(QWidget* parent) :
    BaseClass(parent)
{
    setObjectName("predictiveTextPopup");
    setFocusPolicy(Qt::NoFocus);
    viewport()->setFocusPolicy(Qt::NoFocus);
    verticalScrollBar()->setFocusPolicy(Qt::NoFocus);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setUniformItemSizes(true);
    setFrameShape(QFrame::Box);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    hide();

    connect(this, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) { Q_EMIT wordClicked(row(item)); });
}

void PredictiveTextPopup::setWords(const QStringList& words, int visibleRows)
{
    m_visibleRows = qMax(visibleRows, 1);

    clear();
    addItems(words);
    setCurrentRow(words.isEmpty() ? -1 : 0);

    // Size: the widest word and the visible rows
    const int rowHeight = qMax(sizeHintForRow(0), fontMetrics().height());
    const int rows = qMin(int(words.size()), m_visibleRows);
    const bool hasScrollBar = words.size() > m_visibleRows;
    int width = 0;
    for (const QString& word : words)
    {
        width = qMax(width, fontMetrics().horizontalAdvance(word));
    }
    width += 2 * frameWidth() + fontMetrics().averageCharWidth() * 2;
    if (hasScrollBar)
    {
        width += verticalScrollBar()->sizeHint().width();
    }
    resize(width, rows * rowHeight + 2 * frameWidth());
}

void PredictiveTextPopup::placeAt(const QRect& anchor)
{
    QWidget* window = parentWidget();
    const QRect area = window ? window->rect() : QRect(QPoint(0, 0), size());

    // Under the cursor line, or above it if there is no room below
    int y = anchor.bottom() + 1;
    if (y + height() > area.bottom() && anchor.top() - height() >= area.top())
    {
        y = anchor.top() - height();
    }
    const int x = qMax(area.left(), qMin(anchor.left(), area.right() - width()));
    move(x, y);
    raise();
    show();
}

void PredictiveTextPopup::moveHighlight(int delta)
{
    if (count() == 0)
    {
        return;
    }
    setCurrentRow(((currentRow() + delta) % count() + count()) % count());
}

void PredictiveTextPopup::moveHighlightByPage(int delta)
{
    if (count() == 0)
    {
        return;
    }
    setCurrentRow(qBound(0, currentRow() + delta * m_visibleRows, count() - 1));
}

int PredictiveTextPopup::getRowAtVisiblePosition(int position) const
{
    // The first visible row is the row at the top of the viewport
    const int firstRow = qMax(indexAt(QPoint(1, 1)).row(), 0);
    const int row = firstRow + position;
    return row < count() ? row : -1;
}

}   // namespace pdfplugin
