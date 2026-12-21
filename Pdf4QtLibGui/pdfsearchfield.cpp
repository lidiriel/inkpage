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

#include "pdfsearchfield.h"
#include "pdfwidgettool.h"
#include "pdfwidgetutils.h"

#include <QAction>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QTimer>
#include <QToolButton>

namespace pdfviewer
{

PDFSearchField::PDFSearchField(QWidget* parent) :
    BaseClass(parent),
    m_edit(new QLineEdit(this)),
    m_resultLabel(new QLabel(this)),
    m_previousButton(nullptr),
    m_nextButton(nullptr),
    m_menu(new QMenu(this)),
    m_caseSensitiveAction(nullptr),
    m_wholeWordsAction(nullptr),
    m_previousAction(nullptr),
    m_nextAction(nullptr),
    m_timer(new QTimer(this)),
    m_findTool(nullptr),
    m_resultCount(0)
{
    setObjectName("searchField");
    QHBoxLayout* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_resultLabel);
    layout->addWidget(m_edit);

    m_resultLabel->setObjectName("searchFieldResult");
    m_resultLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_resultLabel->hide();

    // The menu bar doesn't place its corner widget again, when its size changes,
    // so the place of the label is always reserved
    QSizePolicy policy = m_resultLabel->sizePolicy();
    policy.setRetainSizeWhenHidden(true);
    m_resultLabel->setSizePolicy(policy);
    m_resultLabel->setMinimumWidth(m_resultLabel->fontMetrics().horizontalAdvance("9999/9999"));

    m_edit->setObjectName("searchFieldEdit");
    m_edit->setPlaceholderText(tr("Search..."));
    m_edit->setClearButtonEnabled(true);
    m_edit->setFixedWidth(pdf::PDFWidgetUtils::scaleDPI_x(this, DEFAULT_WIDTH));
    m_edit->installEventFilter(this);

    m_previousButton = createResultButton("searchFieldPreviousButton", Qt::UpArrow, true);
    m_nextButton = createResultButton("searchFieldNextButton", Qt::DownArrow, false);
    layout->setSpacing(pdf::PDFWidgetUtils::scaleDPI_x(this, 2));
    layout->addWidget(m_previousButton);
    layout->addWidget(m_nextButton);

    m_caseSensitiveAction = m_menu->addAction(tr("&Case Sensitive"));
    m_caseSensitiveAction->setObjectName("actionSearchCaseSensitive");
    m_caseSensitiveAction->setCheckable(true);
    m_wholeWordsAction = m_menu->addAction(tr("&Whole Words Only"));
    m_wholeWordsAction->setObjectName("actionSearchWholeWords");
    m_wholeWordsAction->setCheckable(true);
    m_menu->addSeparator();

    QAction* menuAction = m_edit->addAction(QIcon(":/resources/find.svg"), QLineEdit::LeadingPosition);
    menuAction->setObjectName("actionSearchMenu");
    menuAction->setToolTip(tr("Search options"));
    connect(menuAction, &QAction::triggered, this, [this]() { m_menu->popup(m_edit->mapToGlobal(QPoint(0, m_edit->height()))); });

    m_timer->setSingleShot(true);
    m_timer->setInterval(SEARCH_DELAY_MS);
    connect(m_timer, &QTimer::timeout, this, &PDFSearchField::search);
    connect(m_edit, &QLineEdit::textChanged, this, &PDFSearchField::onTextEdited);
    connect(m_caseSensitiveAction, &QAction::toggled, this, &PDFSearchField::search);
    connect(m_wholeWordsAction, &QAction::toggled, this, &PDFSearchField::search);
}

void PDFSearchField::setFindTool(pdf::PDFFindTextTool* findTool)
{
    m_findTool = findTool;

    if (m_findTool)
    {
        m_findTool->setSearchField(this);
        connect(m_findTool, &pdf::PDFFindTextTool::searchResultsChanged, this, &PDFSearchField::onResultsChanged);
        connect(m_findTool, &pdf::PDFFindTextTool::searchFieldRequested, this, [this]()
        {
            m_edit->setFocus(Qt::ShortcutFocusReason);
            m_edit->selectAll();

            if (m_searchedText.isEmpty())
            {
                search();
            }
        });
    }
}

void PDFSearchField::addMenuActions(const QList<QAction*>& actions)
{
    m_menu->addActions(actions);

    for (QAction* action : actions)
    {
        if (action->objectName() == "actionFindPrevious")
        {
            m_previousAction = action;
            connectResultButton(m_previousButton, action);
        }
        else if (action->objectName() == "actionFindNext")
        {
            m_nextAction = action;
            connectResultButton(m_nextButton, action);
        }
    }
}

QToolButton* PDFSearchField::createResultButton(const QString& objectName, Qt::ArrowType arrowType, bool isBackward)
{
    QToolButton* button = new QToolButton(this);
    button->setObjectName(objectName);
    button->setArrowType(arrowType);
    button->setAutoRaise(true);
    button->setEnabled(false);

    // The keyboard focus stays in the field, and the menu bar is not made higher
    button->setFocusPolicy(Qt::NoFocus);
    const int size = m_edit->sizeHint().height();
    button->setFixedSize(size, size);

    connect(button, &QToolButton::clicked, this, [this, isBackward]() { goToNextResult(isBackward); });
    return button;
}

void PDFSearchField::connectResultButton(QToolButton* button, QAction* action)
{
    auto updateButton = [button, action]()
    {
        const QString shortcut = action->shortcut().toString(QKeySequence::NativeText);
        button->setEnabled(action->isEnabled());
        button->setToolTip(shortcut.isEmpty() ? action->toolTip() : QString("%1 (%2)").arg(action->toolTip(), shortcut));
    };
    connect(action, &QAction::changed, button, updateButton);
    updateButton();
}

bool PDFSearchField::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_edit && (event->type() == QEvent::KeyPress || event->type() == QEvent::ShortcutOverride))
    {
        QKeyEvent* keyEvent = static_cast<QKeyEvent*>(event);
        const bool isPress = event->type() == QEvent::KeyPress;

        switch (keyEvent->key())
        {
            case Qt::Key_Return:
            case Qt::Key_Enter:
                event->accept();
                if (isPress)
                {
                    goToNextResult(keyEvent->modifiers().testFlag(Qt::ShiftModifier));
                }
                return true;

            case Qt::Key_Escape:
                event->accept();
                if (isPress)
                {
                    m_edit->clear();
                    Q_EMIT leaveRequested();
                }
                return true;

            default:
                break;
        }
    }

    return BaseClass::eventFilter(watched, event);
}

void PDFSearchField::onTextEdited()
{
    if (m_edit->text().isEmpty())
    {
        // The search is ended immediately
        m_timer->stop();
        search();
    }
    else
    {
        m_timer->start();
    }
}

void PDFSearchField::onResultsChanged(int current, int count, bool isFinished)
{
    if (!m_findTool->isActive())
    {
        // Another tool is used, the search can be started again by the Enter key
        m_searchedText.clear();
    }

    m_resultCount = count;
    m_resultLabel->setVisible(!m_searchedText.isEmpty() && isFinished);
    m_resultLabel->setText(QString("%1/%2").arg(current).arg(count));
}

void PDFSearchField::search()
{
    m_timer->stop();

    if (m_findTool)
    {
        m_searchedText = m_edit->text();

        if (!m_searchedText.isEmpty() || m_findTool->isActive())
        {
            m_findTool->search(m_searchedText, m_caseSensitiveAction->isChecked(), m_wholeWordsAction->isChecked());
        }
    }
}

void PDFSearchField::goToNextResult(bool isBackward)
{
    if (m_timer->isActive() || m_searchedText.isEmpty() || m_searchedText != m_edit->text())
    {
        search();
        return;
    }

    if (QAction* action = isBackward ? m_previousAction : m_nextAction; action && m_resultCount > 0)
    {
        action->trigger();
    }
}

}   // namespace pdfviewer
