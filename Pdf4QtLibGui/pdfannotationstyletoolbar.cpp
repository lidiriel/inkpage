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

#include "pdfannotationstyletoolbar.h"
#include "pdfwidgetannotation.h"
#include "pdfadvancedtools.h"
#include "pdfwidgetutils.h"
#include "pdffontdialog.h"

#include <QAction>
#include <QActionGroup>
#include <QColorDialog>
#include <QGuiApplication>
#include <QPainter>
#include <QPixmap>
#include <QMenu>
#include <QToolButton>
#include <QLocale>

namespace pdfviewer
{

PDFAnnotationStyleToolBar::PDFAnnotationStyleToolBar(QWidget* parent) :
    BaseClass(tr("Style"), parent),
    m_colorGroup(new QActionGroup(this)),
    m_widthGroup(new QActionGroup(this)),
    m_colorActions(),
    m_otherColorAction(nullptr),
    m_fillAction(nullptr),
    m_widthActions(),
    m_lineStyleAction(nullptr),
    m_lineStyleActions(),
    m_fontAction(nullptr),
    m_alignmentAction(nullptr),
    m_alignmentActions(),
    m_verticalTextAction(nullptr)
{
    setObjectName("StyleToolBar");
    m_colorGroup->setExclusionPolicy(QActionGroup::ExclusionPolicy::ExclusiveOptional);
    m_widthGroup->setExclusionPolicy(QActionGroup::ExclusionPolicy::ExclusiveOptional);

    const std::array<QString, COLOR_COUNT> colorNames = { tr("Black"), tr("Green"), tr("Light Blue"), tr("Light Green"), tr("Blue"), tr("Gray"),
                                                          tr("Red"), tr("Magenta"), tr("Orange"), tr("Yellow"), tr("White") };
    const std::array<QColor, COLOR_COUNT> colors = getPredefinedColors();
    for (int i = 0; i < COLOR_COUNT; ++i)
    {
        const QColor color = colors[i];
        QAction* action = new QAction(createColorIcon(color), colorNames[i], this);
        action->setObjectName(QString("actionStyleColor%1").arg(i));
        action->setCheckable(true);
        action->setData(color);
        action->setToolTip(tr("Color: %1 (Ctrl+click: fill color)").arg(colorNames[i]));
        m_colorGroup->addAction(action);
        addAction(action);
        connect(action, &QAction::triggered, this, [this, color]() { onColorTriggered(color); });
        m_colorActions[i] = action;
    }

    m_otherColorAction = addAction(QIcon(":/resources/style-color.svg"), tr("Other Color..."));
    m_otherColorAction->setObjectName("actionStyleOtherColor");
    m_otherColorAction->setToolTip(tr("Choose another color (Ctrl+click: fill color)"));
    m_otherColorAction->setCheckable(true);
    connect(m_otherColorAction, &QAction::triggered, this, &PDFAnnotationStyleToolBar::onOtherColorTriggered);

    addSeparator();

    m_fillAction = addAction(QIcon(":/resources/style-fill.svg"), tr("Fill"));
    m_fillAction->setObjectName("actionStyleFill");
    m_fillAction->setCheckable(true);
    m_fillAction->setToolTip(tr("Fill the shapes with a light tint of the color, the background of the inline text in white (Ctrl+Shift+B); Ctrl+click on a color chooses the fill color"));
    m_fillAction->setShortcut(QKeySequence(tr("Ctrl+Shift+B")));
    connect(m_fillAction, &QAction::triggered, this, &PDFAnnotationStyleToolBar::applyFill);

    addSeparator();

    const std::array<QString, PEN_WIDTHS.size()> widthNames = { tr("Fine"), tr("Medium"), tr("Thick") };
    const std::array<QString, PEN_WIDTHS.size()> widthIcons = { "style-width-fine", "style-width-medium", "style-width-thick" };
    for (size_t i = 0; i < PEN_WIDTHS.size(); ++i)
    {
        const pdf::PDFReal penWidth = PEN_WIDTHS[i];
        QAction* action = new QAction(QIcon(QString(":/resources/%1.svg").arg(widthIcons[i])), widthNames[i], this);
        action->setObjectName(QString("actionStyleWidth%1").arg(i));
        action->setCheckable(true);
        action->setToolTip(tr("Pen width: %1 (%2 pt)").arg(widthNames[i]).arg(penWidth));
        m_widthGroup->addAction(action);
        addAction(action);
        connect(action, &QAction::triggered, this, [this, penWidth]() { applyPenWidth(penWidth * getPenWidthScale()); });
        m_widthActions[i] = action;
    }

    // inkpage: style of the line (pen, shapes), a button with a menu after the widths
    QMenu* lineStyleMenu = new QMenu(this);
    QActionGroup* lineStyleGroup = new QActionGroup(this);
    const std::array<pdf::PDFAnnotationBorder::LineStyle, 4> lineStyles = { pdf::PDFAnnotationBorder::LineStyle::Solid, pdf::PDFAnnotationBorder::LineStyle::Dashed,
                                                                           pdf::PDFAnnotationBorder::LineStyle::DashDotted, pdf::PDFAnnotationBorder::LineStyle::Dotted };
    const std::array<QString, 4> lineStyleNames = { tr("Solid Line"), tr("Dashed Line"), tr("Dash-Dotted Line"), tr("Dotted Line") };
    const std::array<QString, 4> lineStyleObjectNames = { "actionStyleLineSolid", "actionStyleLineDashed", "actionStyleLineDashDotted", "actionStyleLineDotted" };
    for (size_t i = 0; i < lineStyles.size(); ++i)
    {
        const pdf::PDFAnnotationBorder::LineStyle lineStyle = lineStyles[i];
        QAction* action = lineStyleMenu->addAction(pdf::PDFAnnotationStyleIcons::createLineStyleIcon(lineStyle), lineStyleNames[i]);
        action->setObjectName(lineStyleObjectNames[i]);
        action->setCheckable(true);
        action->setData(int(lineStyle));
        lineStyleGroup->addAction(action);
        connect(action, &QAction::triggered, this, [this, lineStyle]() { applyLineStyle(lineStyle); });
        m_lineStyleActions[i] = action;
    }

    m_lineStyleAction = addAction(pdf::PDFAnnotationStyleIcons::createLineStyleIcon(pdf::PDFAnnotationBorder::LineStyle::Solid), tr("Line Style"));
    m_lineStyleAction->setObjectName("actionStyleLineStyle");
    m_lineStyleAction->setToolTip(tr("Style of the line: solid, dashed, dash-dotted or dotted"));
    m_lineStyleAction->setMenu(lineStyleMenu);
    if (QToolButton* lineStyleButton = qobject_cast<QToolButton*>(widgetForAction(m_lineStyleAction)))
    {
        lineStyleButton->setPopupMode(QToolButton::InstantPopup);
    }

    // inkpage: the font of the inline texts (like the font button of Xournal++, it shows the font)
    addSeparator();
    m_fontAction = addAction(tr("Font"));
    m_fontAction->setObjectName("actionStyleFont");
    m_fontAction->setToolTip(tr("Font of the inline text"));
    if (QToolButton* fontButton = qobject_cast<QToolButton*>(widgetForAction(m_fontAction)))
    {
        fontButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    }
    connect(m_fontAction, &QAction::triggered, this, &PDFAnnotationStyleToolBar::onFontTriggered);

    // inkpage: horizontal alignment of the inline texts, a button with a menu next to the font
    QMenu* alignmentMenu = new QMenu(this);
    QActionGroup* alignmentGroup = new QActionGroup(this);
    const std::array<Qt::Alignment, 3> alignments = { Qt::AlignLeft, Qt::AlignHCenter, Qt::AlignRight };
    const std::array<QString, 3> alignmentNames = { tr("Align Left"), tr("Align Center"), tr("Align Right") };
    const std::array<QString, 3> alignmentObjectNames = { "actionStyleAlignLeft", "actionStyleAlignCenter", "actionStyleAlignRight" };
    for (size_t i = 0; i < alignments.size(); ++i)
    {
        const Qt::Alignment alignment = alignments[i];
        QAction* action = alignmentMenu->addAction(pdf::PDFAnnotationStyleIcons::createAlignmentIcon(alignment), alignmentNames[i]);
        action->setObjectName(alignmentObjectNames[i]);
        action->setCheckable(true);
        action->setData(int(alignment));
        alignmentGroup->addAction(action);
        connect(action, &QAction::triggered, this, [this, alignment]() { applyAlignment(alignment); });
        m_alignmentActions[i] = action;
    }

    // inkpage: vertical text (letters stacked one below the other, as in a crossword)
    alignmentMenu->addSeparator();
    m_verticalTextAction = alignmentMenu->addAction(pdf::PDFAnnotationStyleIcons::createVerticalTextIcon(), tr("Vertical Text"));
    m_verticalTextAction->setObjectName("actionStyleVerticalText");
    m_verticalTextAction->setToolTip(tr("Letters one below the other, as in a crossword"));
    m_verticalTextAction->setCheckable(true);
    alignmentGroup->addAction(m_verticalTextAction);
    connect(m_verticalTextAction, &QAction::triggered, this, &PDFAnnotationStyleToolBar::applyVerticalText);

    m_alignmentAction = addAction(pdf::PDFAnnotationStyleIcons::createAlignmentIcon(Qt::AlignLeft), tr("Text Alignment"));
    m_alignmentAction->setObjectName("actionStyleAlignment");
    m_alignmentAction->setToolTip(tr("Alignment of the inline text"));
    m_alignmentAction->setMenu(alignmentMenu);
    if (QToolButton* alignmentButton = qobject_cast<QToolButton*>(widgetForAction(m_alignmentAction)))
    {
        alignmentButton->setPopupMode(QToolButton::InstantPopup);
    }

    connect(pdf::PDFAnnotationStyleHub::getInstance(), &pdf::PDFAnnotationStyleHub::activeStyleChanged, this, &PDFAnnotationStyleToolBar::updateActions);
    updateActions();
}

PDFAnnotationStyleToolBar::~PDFAnnotationStyleToolBar()
{

}

void PDFAnnotationStyleToolBar::setAnnotationManager(pdf::PDFWidgetAnnotationManager* annotationManager)
{
    if (m_annotationManager)
    {
        disconnect(m_annotationManager, nullptr, this, nullptr);
    }

    m_annotationManager = annotationManager;

    if (m_annotationManager)
    {
        connect(m_annotationManager, &pdf::PDFWidgetAnnotationManager::selectionChanged, this, &PDFAnnotationStyleToolBar::updateActions);
        connect(m_annotationManager, &pdf::PDFWidgetAnnotationManager::selectedAnnotationsModified, this, &PDFAnnotationStyleToolBar::updateActions);
    }

    updateActions();
}

std::array<QColor, PDFAnnotationStyleToolBar::COLOR_COUNT> PDFAnnotationStyleToolBar::getPredefinedColors()
{
    // Palette of Xournal (xournalpp/palettes/xournal.gpl)
    return { QColor(0, 0, 0), QColor(0, 128, 0), QColor(0, 192, 255), QColor(0, 255, 0), QColor(51, 51, 204), QColor(128, 128, 128),
             QColor(255, 0, 0), QColor(255, 0, 255), QColor(255, 128, 0), QColor(255, 255, 0), QColor(255, 255, 255) };
}

pdf::PDFReal PDFAnnotationStyleToolBar::getPenWidthScale()
{
    const pdf::PDFAnnotationStyleManager* manager = pdf::PDFAnnotationStyleHub::getInstance()->getActiveManager();
    return manager ? manager->getPenWidthScale() : 1.0;
}

QColor PDFAnnotationStyleToolBar::getFillColor(const QColor& strokeColor)
{
    // 35 % of the color and 65 % of white
    auto tint = [](int value) { return qRound(value * 0.35 + 255 * 0.65); };
    return QColor(tint(strokeColor.red()), tint(strokeColor.green()), tint(strokeColor.blue()));
}

QColor PDFAnnotationStyleToolBar::getFillColor(const pdf::PDFAnnotation* annotation)
{
    if (annotation->getType() == pdf::AnnotationType::FreeText)
    {
        return Qt::white;
    }

    return getFillColor(pdf::PDFAnnotation::getDrawColorFromAnnotationColor(annotation->getColor(), 1.0));
}

QColor PDFAnnotationStyleToolBar::getFillColor(const pdf::PDFAnnotationStyleManager* manager, const QColor& strokeColor)
{
    const QColor defaultFillColor = manager->getDefaultFillColor();
    return defaultFillColor.isValid() ? defaultFillColor : getFillColor(strokeColor);
}

void PDFAnnotationStyleToolBar::applyColor(const QColor& color)
{
    if (!color.isValid())
    {
        return;
    }

    if (pdf::PDFAnnotationStyleManager* manager = pdf::PDFAnnotationStyleHub::getInstance()->getActiveManager())
    {
        // The automatic fill (a tint of the stroke) follows the stroke colour, a fill
        // colour chosen by the user (Ctrl+click) is kept
        pdf::PDFAnnotationStyle style = manager->getStyle();
        const bool isAutomaticFill = !manager->getDefaultFillColor().isValid() && style.fillColor.isValid() && style.fillColor.rgba() == getFillColor(style.strokeColor).rgba();
        style.strokeColor = color;
        if (isAutomaticFill)
        {
            style.fillColor = getFillColor(color);
        }
        manager->setStyle(style);
    }
    else if (hasSelection())
    {
        rememberInlineTextStyle([color](pdf::PDFAnnotationStyle& style) { style.strokeColor = color; });
        m_annotationManager->setSelectedAnnotationsColor(color);
    }

    updateActions();
}

void PDFAnnotationStyleToolBar::applyFill(bool enabled)
{
    if (pdf::PDFAnnotationStyleManager* manager = pdf::PDFAnnotationStyleHub::getInstance()->getActiveManager())
    {
        pdf::PDFAnnotationStyle style = manager->getStyle();
        style.fillColor = enabled ? getFillColor(manager, style.strokeColor) : QColor();
        manager->setStyle(style);
    }
    else if (hasSelection())
    {
        rememberInlineTextStyle([enabled](pdf::PDFAnnotationStyle& style) { style.fillColor = enabled ? QColor(Qt::white) : QColor(); });
        m_annotationManager->setSelectedAnnotationsFillColor([enabled](const pdf::PDFAnnotation* annotation)
        {
            return enabled ? getFillColor(annotation) : QColor();
        });
    }

    updateActions();
}

void PDFAnnotationStyleToolBar::applyFillColor(const QColor& color)
{
    pdf::PDFAnnotationStyleManager* manager = pdf::PDFAnnotationStyleHub::getInstance()->getActiveManager();
    if (color.isValid() && !manager && hasSelection() && m_annotationManager->canFillSelectedAnnotations())
    {
        rememberInlineTextStyle([color](pdf::PDFAnnotationStyle& style) { style.fillColor = color; });
        m_annotationManager->setSelectedAnnotationsFillColor([color](const pdf::PDFAnnotation*) { return color; });
        updateActions();
        return;
    }

    if (!color.isValid() || !manager || !manager->getItems().testFlag(pdf::PDFAnnotationStyleManager::FillColor))
    {
        applyColor(color);
        return;
    }

    pdf::PDFAnnotationStyle style = manager->getStyle();
    style.fillColor = color;
    manager->setStyle(style);
    updateActions();
}

bool PDFAnnotationStyleToolBar::isFillColorModifier(Qt::KeyboardModifiers modifiers)
{
    return modifiers.testAnyFlags(Qt::ControlModifier | Qt::ShiftModifier);
}

void PDFAnnotationStyleToolBar::onColorTriggered(const QColor& color)
{
    if (isFillColorModifier(QGuiApplication::keyboardModifiers()))
    {
        applyFillColor(color);
    }
    else
    {
        applyColor(color);
    }

    // The check of the colour buttons shows the stroke colour
    updateActions();
}

void PDFAnnotationStyleToolBar::applyPenWidth(pdf::PDFReal penWidth)
{
    if (pdf::PDFAnnotationStyleManager* manager = pdf::PDFAnnotationStyleHub::getInstance()->getActiveManager())
    {
        pdf::PDFAnnotationStyle style = manager->getStyle();
        style.penWidth = penWidth;
        manager->setStyle(style);
    }
    else if (hasSelection())
    {
        m_annotationManager->setSelectedAnnotationsBorderWidth(penWidth);
    }

    updateActions();
}

void PDFAnnotationStyleToolBar::applyFont(const QString& fontFamily, pdf::PDFReal fontSize)
{
    if (fontFamily.isEmpty() || fontSize <= 0.0)
    {
        return;
    }

    pdf::PDFAnnotationStyleManager* manager = pdf::PDFAnnotationStyleHub::getInstance()->getActiveManager();
    if (manager && manager->getItems().testFlag(pdf::PDFAnnotationStyleManager::Font))
    {
        pdf::PDFAnnotationStyle style = manager->getStyle();
        style.fontFamily = fontFamily;
        style.fontSize = fontSize;
        manager->setStyle(style);
    }
    else if (!manager && hasSelection())
    {
        rememberInlineTextStyle([&fontFamily, fontSize](pdf::PDFAnnotationStyle& style)
        {
            style.fontFamily = fontFamily;
            style.fontSize = fontSize;
        });
        m_annotationManager->setSelectedAnnotationsFont(fontFamily, fontSize);
    }

    updateActions();
}

bool PDFAnnotationStyleToolBar::getCurrentFont(QString* fontFamily, pdf::PDFReal* fontSize) const
{
    const pdf::PDFAnnotationStyleManager* manager = pdf::PDFAnnotationStyleHub::getInstance()->getActiveManager();
    if (manager)
    {
        if (!manager->getItems().testFlag(pdf::PDFAnnotationStyleManager::Font))
        {
            return false;
        }

        *fontFamily = manager->getStyle().fontFamily;
        *fontSize = manager->getStyle().fontSize;
        return true;
    }

    return hasSelection() && m_annotationManager->getSelectedInlineTextFont(fontFamily, fontSize);
}

void PDFAnnotationStyleToolBar::applyLineStyle(pdf::PDFAnnotationBorder::LineStyle lineStyle)
{
    pdf::PDFAnnotationStyleManager* manager = pdf::PDFAnnotationStyleHub::getInstance()->getActiveManager();
    if (manager && manager->getItems().testFlag(pdf::PDFAnnotationStyleManager::LineStyle))
    {
        pdf::PDFAnnotationStyle style = manager->getStyle();
        style.lineStyle = int(lineStyle);
        manager->setStyle(style);
    }
    else if (!manager && hasSelection())
    {
        m_annotationManager->setSelectedAnnotationsLineStyle(lineStyle);
    }

    updateActions();
}

bool PDFAnnotationStyleToolBar::getCurrentLineStyle(pdf::PDFAnnotationBorder::LineStyle* lineStyle) const
{
    const pdf::PDFAnnotationStyleManager* manager = pdf::PDFAnnotationStyleHub::getInstance()->getActiveManager();
    if (manager)
    {
        if (!manager->getItems().testFlag(pdf::PDFAnnotationStyleManager::LineStyle))
        {
            return false;
        }

        *lineStyle = manager->getStyle().getLineStyle();
        return true;
    }

    return hasSelection() && m_annotationManager->getSelectedAnnotationsLineStyle(lineStyle);
}

void PDFAnnotationStyleToolBar::applyAlignment(Qt::Alignment alignment)
{
    alignment &= Qt::AlignHorizontal_Mask;
    if (alignment != Qt::AlignLeft && alignment != Qt::AlignHCenter && alignment != Qt::AlignRight)
    {
        return;
    }

    pdf::PDFAnnotationStyleManager* manager = pdf::PDFAnnotationStyleHub::getInstance()->getActiveManager();
    if (manager && manager->getItems().testFlag(pdf::PDFAnnotationStyleManager::Font))
    {
        pdf::PDFAnnotationStyle style = manager->getStyle();
        style.textAlignment = int(alignment);
        style.verticalText = false;
        manager->setStyle(style);
    }
    else if (!manager && hasSelection())
    {
        rememberInlineTextStyle([alignment](pdf::PDFAnnotationStyle& style)
        {
            style.textAlignment = int(alignment);
            style.verticalText = false;
        });
        m_annotationManager->setSelectedAnnotationsAlignment(alignment);
    }

    updateActions();
}

bool PDFAnnotationStyleToolBar::getCurrentAlignment(Qt::Alignment* alignment) const
{
    const pdf::PDFAnnotationStyleManager* manager = pdf::PDFAnnotationStyleHub::getInstance()->getActiveManager();
    if (manager)
    {
        if (!manager->getItems().testFlag(pdf::PDFAnnotationStyleManager::Font))
        {
            return false;
        }

        *alignment = Qt::Alignment(manager->getStyle().textAlignment);
        return true;
    }

    return hasSelection() && m_annotationManager->getSelectedInlineTextAlignment(alignment);
}

void PDFAnnotationStyleToolBar::applyVerticalText()
{
    pdf::PDFAnnotationStyleManager* manager = pdf::PDFAnnotationStyleHub::getInstance()->getActiveManager();
    if (manager && manager->getItems().testFlag(pdf::PDFAnnotationStyleManager::Font))
    {
        pdf::PDFAnnotationStyle style = manager->getStyle();
        style.verticalText = true;
        manager->setStyle(style);
    }
    else if (!manager && hasSelection())
    {
        rememberInlineTextStyle([](pdf::PDFAnnotationStyle& style) { style.verticalText = true; });
        m_annotationManager->setSelectedAnnotationsVertical(true);
    }

    updateActions();
}

bool PDFAnnotationStyleToolBar::getCurrentVerticalText(bool* vertical) const
{
    const pdf::PDFAnnotationStyleManager* manager = pdf::PDFAnnotationStyleHub::getInstance()->getActiveManager();
    if (manager)
    {
        if (!manager->getItems().testFlag(pdf::PDFAnnotationStyleManager::Font))
        {
            return false;
        }

        *vertical = manager->getStyle().verticalText;
        return true;
    }

    return hasSelection() && m_annotationManager->getSelectedInlineTextVertical(vertical);
}

void PDFAnnotationStyleToolBar::onFontTriggered()
{
    QString fontFamily;
    pdf::PDFReal fontSize = 0.0;
    if (!getCurrentFont(&fontFamily, &fontSize))
    {
        return;
    }

    pdf::PDFFontDialog dialog(this);
    dialog.setFontFamily(fontFamily);
    dialog.setFontSize(fontSize);
    if (dialog.exec() == QDialog::Accepted)
    {
        applyFont(dialog.getFontFamily(), dialog.getFontSize());
    }
}

void PDFAnnotationStyleToolBar::updateActions()
{
    const pdf::PDFAnnotationStyleManager* manager = pdf::PDFAnnotationStyleHub::getInstance()->getActiveManager();
    const pdf::PDFAnnotationStyleManager::StyleItems items = manager ? manager->getItems() : pdf::PDFAnnotationStyleManager::StyleItems();
    const bool isSelection = !manager && hasSelection();

    const bool canSetColor = isSelection || items.testFlag(pdf::PDFAnnotationStyleManager::StrokeColor);
    const bool canSetFill = items.testFlag(pdf::PDFAnnotationStyleManager::FillColor) || (isSelection && m_annotationManager->canFillSelectedAnnotations());
    const bool canSetWidth = isSelection || items.testFlag(pdf::PDFAnnotationStyleManager::PenWidth);

    // The actions display the style of the active tool, or the color of the selected
    // annotations, when they have the same color
    pdf::PDFAnnotationStyle style = manager ? manager->getStyle() : pdf::PDFAnnotationStyle();
    const bool showColor = manager || isSelection;
    if (isSelection)
    {
        style.strokeColor = m_annotationManager->getSelectedAnnotationsColor();
    }

    bool isPredefinedColor = false;
    for (QAction* action : m_colorActions)
    {
        const bool isChecked = showColor && canSetColor && style.strokeColor.isValid() && action->data().value<QColor>().rgb() == style.strokeColor.rgb();
        action->setEnabled(canSetColor);
        action->setChecked(isChecked);
        isPredefinedColor = isPredefinedColor || isChecked;
    }

    // The "other color" button is checked when the color of the tool (or of the
    // selection) is not a predefined color. It keeps showing the last other color,
    // also when a predefined color is selected afterwards.
    const bool isOtherColor = showColor && canSetColor && style.strokeColor.isValid() && !isPredefinedColor;
    if (isOtherColor)
    {
        m_otherColor = style.strokeColor;
    }
    m_otherColorAction->setEnabled(canSetColor);
    m_otherColorAction->setChecked(isOtherColor);
    m_otherColorAction->setIcon(canSetColor && m_otherColor.isValid() ? createOtherColorIcon(m_otherColor) : QIcon(":/resources/style-color.svg"));

    const QColor fillColor = !canSetFill ? QColor() : (manager ? style.fillColor : m_annotationManager->getSelectedAnnotationsFillColor());
    m_fillAction->setEnabled(canSetFill);
    m_fillAction->setChecked(fillColor.isValid());
    m_fillAction->setIcon(fillColor.isValid() ? createColorBarIcon(":/resources/style-fill.svg", fillColor) : QIcon(":/resources/style-fill.svg"));

    // The widths of the active tool can be a multiple of the predefined widths (highlighter)
    const std::array<QString, PEN_WIDTHS.size()> widthNames = { tr("Fine"), tr("Medium"), tr("Thick") };
    const pdf::PDFReal penWidthScale = getPenWidthScale();
    for (size_t i = 0; i < PEN_WIDTHS.size(); ++i)
    {
        const pdf::PDFReal penWidth = PEN_WIDTHS[i] * penWidthScale;
        m_widthActions[i]->setEnabled(canSetWidth);
        m_widthActions[i]->setChecked(manager && canSetWidth && qFuzzyCompare(style.penWidth, penWidth));
        m_widthActions[i]->setToolTip(tr("Pen width: %1 (%2 pt)").arg(widthNames[i]).arg(penWidth));
    }

    // The font button shows the font of the active tool (or of the selected inline text)
    QString fontFamily;
    pdf::PDFReal fontSize = 0.0;
    const bool canSetFont = getCurrentFont(&fontFamily, &fontSize);
    m_fontAction->setEnabled(canSetFont);
    m_fontAction->setText(canSetFont ? QString("%1 %2").arg(fontFamily, QLocale().toString(fontSize)) : tr("Font"));

    // The line style button shows the line style of the active tool (or of the selection)
    pdf::PDFAnnotationBorder::LineStyle lineStyle = pdf::PDFAnnotationBorder::LineStyle::Solid;
    const bool canSetLineStyle = getCurrentLineStyle(&lineStyle);
    m_lineStyleAction->setEnabled(canSetLineStyle);
    m_lineStyleAction->setIcon(pdf::PDFAnnotationStyleIcons::createLineStyleIcon(canSetLineStyle ? lineStyle : pdf::PDFAnnotationBorder::LineStyle::Solid));
    for (QAction* action : m_lineStyleActions)
    {
        action->setChecked(canSetLineStyle && action->data().toInt() == int(lineStyle));
    }

    // The alignment button shows the alignment of the active tool (or of the selected inline text)
    Qt::Alignment alignment = Qt::AlignLeft;
    const bool canSetAlignment = getCurrentAlignment(&alignment);
    m_alignmentAction->setEnabled(canSetAlignment);
    bool isVertical = false;
    getCurrentVerticalText(&isVertical);
    isVertical = isVertical && canSetAlignment;
    m_alignmentAction->setIcon(isVertical ? pdf::PDFAnnotationStyleIcons::createVerticalTextIcon()
                                          : pdf::PDFAnnotationStyleIcons::createAlignmentIcon(canSetAlignment ? alignment : Qt::AlignLeft));
    m_verticalTextAction->setChecked(isVertical);
    for (QAction* action : m_alignmentActions)
    {
        action->setChecked(canSetAlignment && !isVertical && action->data().toInt() == int(alignment));
    }
}

void PDFAnnotationStyleToolBar::onOtherColorTriggered()
{
    // The modifier is read at the click, before the dialog is shown
    const bool isFillColor = isFillColorModifier(QGuiApplication::keyboardModifiers());
    const pdf::PDFAnnotationStyleManager* manager = pdf::PDFAnnotationStyleHub::getInstance()->getActiveManager();
    QColor initialColor = manager ? manager->getStyle().strokeColor : (hasSelection() ? m_annotationManager->getSelectedAnnotationsColor() : QColor());
    if (!initialColor.isValid())
    {
        initialColor = Qt::red;
    }
    const QColor fillColor = manager ? manager->getStyle().fillColor : (hasSelection() ? m_annotationManager->getSelectedAnnotationsFillColor() : QColor());
    if (isFillColor && fillColor.isValid())
    {
        initialColor = fillColor;
    }

    QColorDialog dialog(initialColor, this);
    dialog.setWindowTitle(isFillColor ? tr("Select Fill Color") : tr("Select Color"));
    dialog.setOption(QColorDialog::ShowAlphaChannel, false);
    dialog.setOption(QColorDialog::DontUseNativeDialog, true);
    if (dialog.exec() == QDialog::Accepted)
    {
        if (isFillColor)
        {
            applyFillColor(dialog.selectedColor());
        }
        else
        {
            applyColor(dialog.selectedColor());
        }
    }

    // Clicking toggled the button: restore its state when the dialog was cancelled
    updateActions();
}

QIcon PDFAnnotationStyleToolBar::createColorIcon(const QColor& color) const
{
    const int size = 64;
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(QColor(90, 90, 90), 3.0));
    painter.setBrush(color);
    painter.drawEllipse(QRectF(8, 8, size - 16, size - 16));
    painter.end();

    return QIcon(pixmap);
}

QIcon PDFAnnotationStyleToolBar::createOtherColorIcon(const QColor& color) const
{
    // A color picker pen above a bar of the current color, so the button
    // cannot be mistaken for one of the predefined (round) color swatches.
    return createColorBarIcon(":/resources/style-other-color.svg", color);
}

QIcon PDFAnnotationStyleToolBar::createColorBarIcon(const QString& iconFileName, const QColor& color) const
{
    const int size = 64;
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    QIcon(iconFileName).paint(&painter, QRect(14, 0, 44, 44));
    painter.setPen(QPen(QColor(90, 90, 90), 3.0));
    painter.setBrush(color);
    painter.drawRoundedRect(QRectF(4, 48, size - 8, 13), 3.0, 3.0);
    painter.end();

    return QIcon(pixmap);
}

bool PDFAnnotationStyleToolBar::hasSelection() const
{
    return m_annotationManager && m_annotationManager->hasSelection();
}

void PDFAnnotationStyleToolBar::rememberInlineTextStyle(const std::function<void(pdf::PDFAnnotationStyle&)>& change)
{
    // The selection holds an inline text, when the font of an inline text can be read
    if (!m_annotationManager || !m_annotationManager->getSelectedInlineTextFont(nullptr, nullptr))
    {
        return;
    }

    const QString styleId = pdf::PDFAnnotationStyleSettings::STYLE_INLINE_TEXT;
    pdf::PDFAnnotationStyle style = pdf::PDFAnnotationStyleSettings::getStyle(styleId, pdf::PDFCreateFreeTextTool::createDefaultStyle());
    change(style);
    pdf::PDFAnnotationStyleSettings::setStyle(styleId, style);
}

}   // namespace pdfviewer
