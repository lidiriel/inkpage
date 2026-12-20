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

#ifndef PDFANNOTATIONSTYLETOOLBAR_H
#define PDFANNOTATIONSTYLETOOLBAR_H

#include "pdfviewerglobal.h"
#include "pdfannotationstyle.h"

#include <QToolBar>
#include <QPointer>

#include <array>
#include <functional>

class QActionGroup;

namespace pdf
{
class PDFAnnotation;
class PDFWidgetAnnotationManager;
}

namespace pdfviewer
{

/// Toolbar of the annotation style (like the colour palette of Xournal++): the
/// predefined colours, another colour from the colour dialog, the fill and the
/// pen width. When an annotation tool is active, the toolbar edits the style of
/// that tool (style hub); otherwise the colour and the pen width are applied to
/// the selected annotations.
class PDF4QTLIBGUILIBSHARED_EXPORT PDFAnnotationStyleToolBar : public QToolBar
{
    Q_OBJECT

private:
    using BaseClass = QToolBar;

public:
    /// Predefined colours (palette of Xournal)
    static constexpr int COLOR_COUNT = 11;

    /// Predefined pen widths (in points): fine, medium, thick
    static constexpr std::array<pdf::PDFReal, 3> PEN_WIDTHS = { 1.0, 2.0, 4.0 };

    explicit PDFAnnotationStyleToolBar(QWidget* parent);
    virtual ~PDFAnnotationStyleToolBar() override;

    /// Sets the annotation manager, whose selected annotations are changed,
    /// when no annotation tool is active (can be nullptr)
    void setAnnotationManager(pdf::PDFWidgetAnnotationManager* annotationManager);

    /// Returns the predefined colours of the toolbar
    static std::array<QColor, COLOR_COUNT> getPredefinedColors();

    /// Returns the fill colour used for the given stroke colour (a lighter tint)
    static QColor getFillColor(const QColor& strokeColor);

    /// Returns the fill colour used, when the fill of the annotation is turned on: the
    /// background of an inline text is white, the other annotations get a tint of their colour
    static QColor getFillColor(const pdf::PDFAnnotation* annotation);

    /// Returns the fill colour used, when the fill of the style is turned on
    static QColor getFillColor(const pdf::PDFAnnotationStyleManager* manager, const QColor& strokeColor);

    /// Returns the factor of the predefined pen widths of the active tool (1 without active tool)
    static pdf::PDFReal getPenWidthScale();

    /// Applies the colour to the style of the active tool, or to the selected annotations
    void applyColor(const QColor& color);

    /// Turns the fill of the style of the active tool, or of the selected annotations, on or off
    void applyFill(bool enabled);

    /// Sets the fill colour of the active tool, or of the selected annotations (Ctrl or
    /// Shift + click on a colour); without fill, the colour becomes the stroke colour
    void applyFillColor(const QColor& color);

    /// Returns true, if the modifier of the fill colour (Ctrl or Shift) is pressed
    static bool isFillColorModifier(Qt::KeyboardModifiers modifiers);

    /// Applies the pen width to the style of the active tool, or to the selected annotations
    void applyPenWidth(pdf::PDFReal penWidth);

    /// Applies the line style to the style of the active tool (pen, shapes), or to the selected strokes and shapes
    void applyLineStyle(pdf::PDFAnnotationBorder::LineStyle lineStyle);

    /// Returns the line style of the active tool, or of the selected strokes and shapes
    /// \returns false, if the line style cannot be set
    bool getCurrentLineStyle(pdf::PDFAnnotationBorder::LineStyle* lineStyle) const;

    /// Applies the font to the style of the active tool (inline text), or to the selected inline texts
    void applyFont(const QString& fontFamily, pdf::PDFReal fontSize);

    /// Returns the font of the active tool, or of the selected inline text
    /// \returns false, if the font cannot be set
    bool getCurrentFont(QString* fontFamily, pdf::PDFReal* fontSize) const;

    /// Applies the horizontal alignment to the style of the active tool (inline text), or to the selected inline texts
    /// \param alignment Qt::AlignLeft, Qt::AlignHCenter or Qt::AlignRight
    void applyAlignment(Qt::Alignment alignment);

    /// Returns the horizontal alignment of the active tool, or of the selected inline text
    /// \returns false, if the alignment cannot be set
    bool getCurrentAlignment(Qt::Alignment* alignment) const;

    /// inkpage: makes the text of the active tool (inline text), or the selected inline
    /// texts, vertical (the letters stacked one below the other); an alignment makes it
    /// horizontal again
    void applyVerticalText();

    /// inkpage: returns, whether the text of the active tool, or the selected inline
    /// text, is vertical
    /// \returns false, if the text cannot be vertical
    bool getCurrentVerticalText(bool* vertical) const;

    /// Updates the state of the actions from the active style or the selection
    void updateActions();

private:
    void onOtherColorTriggered();
    void onFontTriggered();

    QIcon createColorIcon(const QColor& color) const;
    QIcon createOtherColorIcon(const QColor& color) const;
    QIcon createColorBarIcon(const QString& iconFileName, const QColor& color) const;
    void onColorTriggered(const QColor& color);
    bool hasSelection() const;

    /// inkpage: a change of the selected inline texts is also the style of the next
    /// inline text (stored style of the inline text tool, reloaded when the tool is chosen)
    void rememberInlineTextStyle(const std::function<void(pdf::PDFAnnotationStyle&)>& change);

    QPointer<pdf::PDFWidgetAnnotationManager> m_annotationManager;
    QActionGroup* m_colorGroup;
    QActionGroup* m_widthGroup;
    std::array<QAction*, COLOR_COUNT> m_colorActions;
    QAction* m_otherColorAction;
    QColor m_otherColor; ///< Last color which is not a predefined color, shown by m_otherColorAction
    QAction* m_fillAction;
    std::array<QAction*, PEN_WIDTHS.size()> m_widthActions;
    QAction* m_lineStyleAction; ///< Button of the line style, its menu has the line styles
    std::array<QAction*, 4> m_lineStyleActions;
    QAction* m_fontAction;
    QAction* m_alignmentAction; ///< Button of the alignment, its menu has the alignments
    std::array<QAction*, 3> m_alignmentActions;
    QAction* m_verticalTextAction; ///< inkpage: vertical text, in the menu of the alignment
};

}   // namespace pdfviewer

#endif // PDFANNOTATIONSTYLETOOLBAR_H
