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


#ifndef PDFANNOTATIONPROPERTIESDIALOG_H
#define PDFANNOTATIONPROPERTIESDIALOG_H

#include "pdfwidgetsglobal.h"
#include "pdfannotationmanipulator.h"

#include <QDialog>
#include <QToolButton>

#include <array>

class QLabel;
class QSlider;
class QCheckBox;
class QComboBox;
class QFormLayout;
class QPushButton;
class QButtonGroup;
class QPlainTextEdit;
class QDoubleSpinBox;

namespace pdf
{

/// inkpage: button showing a color, a click opens the color window
class PDF4QTLIBWIDGETSSHARED_EXPORT PDFColorButton : public QToolButton
{
    Q_OBJECT

private:
    using BaseClass = QToolButton;

public:
    explicit PDFColorButton(QWidget* parent);

    QColor getColor() const { return m_color; }
    void setColor(const QColor& color);

Q_SIGNALS:
    void colorChanged(const QColor& color);

private:
    void onClicked();

    QColor m_color;
};

/// inkpage: simplified window editing an annotation: the text, the font and the
/// alignment of an inline text, the colors (text, background, border or line), the
/// width and the style of the line, the opacity, the start and the end of a line
/// (arrows). Only the properties supported by the annotation are shown (see
/// PDFAnnotationProperties): the border width and the line style of an inline text
/// are shown, when it has a border; the lines have no background (a polyline has one); the opacity of
/// a shape is the opacity of its background, the opacity of a pen stroke is the
/// opacity of the whole stroke (as of a sticky note or a text markup). A sticky note
/// and a file attachment have a comment.
class PDF4QTLIBWIDGETSSHARED_EXPORT PDFAnnotationPropertiesDialog : public QDialog
{
    Q_OBJECT

private:
    using BaseClass = QDialog;

public:
    /// \param properties Properties of the annotation (PDFAnnotationManipulator::getProperties)
    /// \param parent Parent widget
    explicit PDFAnnotationPropertiesDialog(const PDFAnnotationProperties& properties, QWidget* parent);
    virtual ~PDFAnnotationPropertiesDialog() override;

    /// Returns the properties edited in the window
    PDFAnnotationProperties getProperties() const;

    /// Sets the font of the text (the font button opens the font window to choose it)
    void setTextFont(const QString& fontFamily, PDFReal fontSize);

private:
    void onFontButtonClicked();
    void updateTextFont();
    void updateBorderRows();
    void updateOpacityLabel();
    void updateOpacityRow();

    /// Is the opacity the opacity of the whole annotation (pen, highlighter, sticky
    /// note, text markup, file attachment), not only of its background?
    bool isWholeOpacity() const;

    /// Has the annotation a background (closed shapes, inline text, pen)?
    bool hasBackground() const;

    PDFAnnotationProperties m_properties;
    QString m_fontFamily;
    PDFReal m_fontSize;

    QFormLayout* m_appearanceLayout;
    QPlainTextEdit* m_textEdit;
    QPushButton* m_fontButton;
    QButtonGroup* m_alignmentGroup;
    PDFColorButton* m_textColorButton;
    PDFColorButton* m_fillColorButton;
    QCheckBox* m_noFillCheckBox;
    PDFColorButton* m_strokeColorButton;
    QCheckBox* m_noStrokeCheckBox;
    QDoubleSpinBox* m_borderWidthSpinBox;
    QComboBox* m_lineStyleComboBox;
    QSlider* m_opacitySlider;
    QLabel* m_opacityLabel;
    QComboBox* m_startLineEndingComboBox;
    QComboBox* m_endLineEndingComboBox;
};

}   // namespace pdf

#endif // PDFANNOTATIONPROPERTIESDIALOG_H
