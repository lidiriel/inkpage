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

#ifndef PDFEDITORMAINWINDOW_H
#define PDFEDITORMAINWINDOW_H

#include "pdfglobal.h"
#include "pdfviewerglobal.h"
#include "pdfcatalog.h"
#include "pdfrenderer.h"
#include "pdfprogress.h"
#include "pdfdocument.h"
#include "pdfviewersettings.h"
#include "pdfdocumentreader.h"
#include "pdfdocumentpropertiesdialog.h"
#include "pdfwidgettool.h"
#include "pdfrecentfilemanager.h"
#include "pdfannotation.h"
#include "pdfform.h"
#include "pdfundoredomanager.h"
#include "pdfplugin.h"
#include "pdfprogramcontroller.h"
#include "pdfwintaskbarprogress.h"

#include <QFuture>
#include <QTreeView>
#include <QMainWindow>
#include <QFutureWatcher>
#include <QLabel>
#include <QProgressBar>

class QLabel;
class QAction;
class QLineEdit;
class QSpinBox;
class QSettings;
class QDoubleSpinBox;

namespace Ui
{
class PDFEditorMainWindow;
}

namespace pdf
{
class PDFAction;
class PDFWidget;
class PDFDocument;
class PDFOptionalContentTreeItemModel;
}

namespace pdfviewer
{
class PDFActionComboBox;
class PDFSidebarWidget;
class PDFAdvancedFindWidget;
class PDFAnnotationStyleToolBar;
class PDFToolBarManager;

class PDF4QTLIBGUILIBSHARED_EXPORT PDFEditorMainWindow : public QMainWindow, public IMainWindow
{
    Q_OBJECT

public:
    explicit PDFEditorMainWindow(QWidget *parent = nullptr);
    virtual ~PDFEditorMainWindow() override;

    virtual void closeEvent(QCloseEvent* event) override;
    virtual void showEvent(QShowEvent* event) override;

    PDFProgramController* getProgramController() const { return m_programController; }
    virtual PDFToolBarManager* getToolBarManager() const override final { return m_toolBarManager; }

    virtual void updateUI(bool fullUpdate) override;
    virtual QMenu* addToolMenu(QString name, pdf::PDFPlugin::PluginMenuLocation location) override;
    virtual void setStatusBarMessage(QString message, int time) override;
    virtual void setDocument(const pdf::PDFModifiedDocument& document) override;
    virtual void adjustToolbar(QToolBar* toolbar) override final;
    virtual pdf::PDFTextSelection getSelectedText() const override;
    virtual QMenu* createPopupMenu() override;

    /// Moves all toolbars of the main window (the standard toolbar and the toolbars
    /// of the plugins) into the toolbar area, their order and rows/columns are kept
    void setToolBarsArea(Qt::ToolBarArea area);

protected:
    virtual void dragEnterEvent(QDragEnterEvent* event) override;
    virtual void dragMoveEvent(QDragMoveEvent* event) override;
    virtual void dropEvent(QDropEvent* event) override;

private:
    void onSidebarVisibilityRequested();
    void onThumbnailContextMenuRequested(pdf::PDFInteger pageIndex, QPoint globalPosition);
    void onActionQuitTriggered();

    /// Goes to the page entered in the spin box (navigation toolbar or sidebar)
    void onPageNumberSpinboxEditingFinished(QSpinBox* spinBox);
    void onPageZoomSpinboxEditingFinished();

    void onProgressStarted(pdf::ProgressStartupInfo info);
    void onProgressStep(int percentage);
    void onProgressFinished();

    void updateDeveloperMenu();

    /// Creates the actions organizing the pages (blank pages, duplication, removal,
    /// reordering, backgrounds), the Pages menu and the Pages toolbar
    void initializePageActions();

    /// Creates the toolbar with the annotation tools of the Insert menu
    QToolBar* createInsertToolBar();

    /// Creates the actions, which place the toolbars at the top or at the right side
    void initializeToolBarPositionActions();

    /// Creates the action View > Status Bar, which shows or hides the status bar
    /// (the choice is stored in the settings)
    void initializeStatusBarAction();

    /// Places the zoom actions and the zoom spin box at the right side of the status bar
    void initializeStatusBarZoom();

    /// Replaces the title of the sidebar by a small toolbar with the navigation
    /// actions, followed by the float and close buttons of the dock widget
    void initializeSidebarTitleBar();

    /// Copies the state of the page number spin box of the navigation toolbar
    /// (current page, page count) to the one in the title bar of the sidebar
    void updateSidebarPageNumber();
    void onSidebarPageEntered();

    /// Collapses the sidebar (only the buttons of its pages are shown), or expands it
    void setSidebarCollapsed(bool collapsed);
    void updateSidebarCollapsedWidth();

    /// Returns the text of the menu entry of the background
    static QString getBackgroundText(pdf::PDFPageOrganizer::Background background);

    /// Settings key of the visibility of the status bar
    static constexpr const char* STATUS_BAR_VISIBLE_KEY = "statusBarVisible";
    static constexpr const char* SIDEBAR_COLLAPSED_KEY = "sidebarCollapsed";
    static constexpr const char* SIDEBAR_EXPANDED_WIDTH_KEY = "sidebarExpandedWidth";

    /// Hides the entries, which are not offered by inkpage. The actions and their
    /// code are kept, they are only removed from the menus, toolbars and quick search.
    void initializeHiddenActions();
    PDFActionComboBox* initializeFindActionDialog();

    /// Checks the toolbar position action corresponding to the area of the standard toolbar
    void updateToolBarPositionActions();

    QIcon createStickyNoteIcon(QString key) const;

    Ui::PDFEditorMainWindow* ui;
    PDFActionManager* m_actionManager;
    PDFProgramController* m_programController;

    PDFSidebarWidget* m_sidebarWidget;
    QMenu* m_pagesMenu;
    PDFAnnotationStyleToolBar* m_styleToolBar;
    PDFToolBarManager* m_toolBarManager;
    QDockWidget* m_sidebarDockWidget;
    PDFAdvancedFindWidget* m_advancedFindWidget;
    QDockWidget* m_advancedFindDockWidget;
    QSpinBox* m_pageNumberSpinBox;
    QLabel* m_pageNumberLabel;
    QLineEdit* m_sidebarPageEdit;
    QLabel* m_sidebarPageCountLabel;
    QAction* m_sidebarCollapseAction;
    int m_sidebarExpandedWidth;
    QDoubleSpinBox* m_pageZoomSpinBox;
    QMenu* m_toolBarPositionMenu;
    QAction* m_toolBarsTopAction;
    QAction* m_toolBarsRightAction;
    bool m_isLoadingUI;
    pdf::PDFProgress* m_progress;
    PDFWinTaskBarProgress* m_progressTaskbarIndicator;

    QProgressBar* m_progressBarOnStatusBar;
    QLabel* m_progressBarLeftLabelOnStatusBar;
    bool m_isChangingProgressStep;
};

}   // namespace pdfviewer

#endif // PDFEDITORMAINWINDOW_H
