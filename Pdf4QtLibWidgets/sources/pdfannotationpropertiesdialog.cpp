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


#include "pdfannotationpropertiesdialog.h"
#include "pdfannotationstyle.h"
#include "pdffontdialog.h"

#include <QLabel>
#include <QSlider>
#include <QPainter>
#include <QCheckBox>
#include <QComboBox>
#include <QGroupBox>
#include <QFormLayout>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QButtonGroup>
#include <QColorDialog>
#include <QPlainTextEdit>
#include <QDoubleSpinBox>
#include <QDialogButtonBox>

namespace pdf
{

PDFColorButton::PDFColorButton(QWidget* parent) :
    BaseClass(parent)
{
    setIconSize(QSize(40, 16));
    setToolTip(tr("Choose the color"));
    connect(this, &QToolButton::clicked, this, &PDFColorButton::onClicked);
    setColor(Qt::black);
}

void PDFColorButton::setColor(const QColor& color)
{
    if (!color.isValid())
    {
        return;
    }

    const bool isChanged = m_color.rgb() != color.rgb() || !m_color.isValid();
    m_color = color;
    m_color.setAlpha(255);

    QPixmap pixmap(iconSize());
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(QColor(90, 90, 90), 1.0));
    painter.setBrush(m_color);
    painter.drawRoundedRect(QRectF(pixmap.rect()).adjusted(0.5, 0.5, -0.5, -0.5), 3.0, 3.0);
    painter.end();
    setIcon(QIcon(pixmap));

    if (isChanged)
    {
        Q_EMIT colorChanged(m_color);
    }
}

void PDFColorButton::onClicked()
{
    QColorDialog dialog(m_color, this);
    dialog.setWindowTitle(tr("Select Color"));
    dialog.setOption(QColorDialog::ShowAlphaChannel, false);
    dialog.setOption(QColorDialog::DontUseNativeDialog, true);
    if (dialog.exec() == QDialog::Accepted)
    {
        setColor(dialog.selectedColor());
    }
}

PDFAnnotationPropertiesDialog::PDFAnnotationPropertiesDialog(const PDFAnnotationProperties& properties, QWidget* parent) :
    BaseClass(parent),
    m_properties(properties),
    m_fontFamily(properties.fontFamily),
    m_fontSize(properties.fontSize),
    m_appearanceLayout(new QFormLayout()),
    m_textEdit(new QPlainTextEdit(this)),
    m_fontButton(new QPushButton(this)),
    m_alignmentGroup(new QButtonGroup(this)),
    m_textColorButton(new PDFColorButton(this)),
    m_fillColorButton(new PDFColorButton(this)),
    m_noFillCheckBox(new QCheckBox(tr("None"), this)),
    m_strokeColorButton(new PDFColorButton(this)),
    m_noStrokeCheckBox(new QCheckBox(tr("None"), this)),
    m_borderWidthSpinBox(new QDoubleSpinBox(this)),
    m_lineStyleComboBox(new QComboBox(this)),
    m_opacitySlider(new QSlider(Qt::Horizontal, this)),
    m_opacityLabel(new QLabel(this)),
    m_startLineEndingComboBox(new QComboBox(this)),
    m_endLineEndingComboBox(new QComboBox(this))
{
    using Property = PDFAnnotationProperties::Property;
    const PDFAnnotationProperties::Properties supported = properties.supported;
    const bool isText = supported.testFlag(Property::Text);

    setObjectName("annotationPropertiesDialog");
    switch (properties.type)
    {
        case AnnotationType::FreeText:
            setWindowTitle(tr("Edit Inline Text"));
            break;

        case AnnotationType::Line:
        case AnnotationType::Polyline:
            setWindowTitle(tr("Edit Line"));
            break;

        case AnnotationType::Square:
        case AnnotationType::Circle:
        case AnnotationType::Polygon:
            setWindowTitle(tr("Edit Shape"));
            break;

        case AnnotationType::Ink:
            setWindowTitle(supported.testFlag(Property::BorderWidth) ? tr("Edit Pen Stroke") : tr("Edit Highlighter Stroke"));
            break;

        case AnnotationType::Text:
            setWindowTitle(tr("Edit Note"));
            break;

        case AnnotationType::Highlight:
        case AnnotationType::Underline:
        case AnnotationType::StrikeOut:
        case AnnotationType::Squiggly:
            setWindowTitle(tr("Edit Text Markup"));
            break;

        case AnnotationType::FileAttachment:
            setWindowTitle(tr("Edit File Attachment"));
            break;

        default:
            setWindowTitle(tr("Edit Annotation"));
            break;
    }

    QVBoxLayout* layout = new QVBoxLayout(this);

    // Text, font and alignment
    m_textEdit->setObjectName("textEdit");
    m_fontButton->setObjectName("fontButton");
    m_fontButton->setToolTip(tr("Choose the font and its size"));
    if (isText)
    {
        QGroupBox* textGroup = new QGroupBox(tr("Text"), this);
        QVBoxLayout* textLayout = new QVBoxLayout(textGroup);
        m_textEdit->setPlainText(properties.text);
        m_textEdit->setTabChangesFocus(true);
        textLayout->addWidget(m_textEdit, 1);

        QHBoxLayout* fontLayout = new QHBoxLayout();
        fontLayout->addWidget(m_fontButton);
        fontLayout->addStretch(1);

        const std::array<std::pair<Qt::Alignment, QString>, 3> alignments = {
            std::make_pair(Qt::Alignment(Qt::AlignLeft), tr("Align Left")),
            std::make_pair(Qt::Alignment(Qt::AlignHCenter), tr("Align Center")),
            std::make_pair(Qt::Alignment(Qt::AlignRight), tr("Align Right"))
        };
        const std::array<const char*, 3> alignmentNames = { "alignLeftButton", "alignCenterButton", "alignRightButton" };
        for (size_t i = 0; i < alignments.size(); ++i)
        {
            QToolButton* button = new QToolButton(textGroup);
            button->setObjectName(alignmentNames[i]);
            button->setIcon(PDFAnnotationStyleIcons::createAlignmentIcon(alignments[i].first));
            button->setToolTip(alignments[i].second);
            button->setCheckable(true);
            button->setChecked((properties.alignment & Qt::AlignHorizontal_Mask) == alignments[i].first);
            if (properties.vertical)
            {
                // inkpage: the letters of a vertical text are centered (the alignment button
                // of the style toolbar makes the text horizontal again)
                button->setEnabled(false);
                button->setToolTip(tr("The letters of a vertical text are centered"));
            }
            m_alignmentGroup->addButton(button, int(alignments[i].first));
            fontLayout->addWidget(button);
        }
        if (!m_alignmentGroup->checkedButton())
        {
            m_alignmentGroup->buttons().front()->setChecked(true);
        }

        textLayout->addLayout(fontLayout);
        layout->addWidget(textGroup, 1);

        connect(m_fontButton, &QPushButton::clicked, this, &PDFAnnotationPropertiesDialog::onFontButtonClicked);
    }
    else if (supported.testFlag(Property::Comment))
    {
        // The comment of a sticky note or of a file attachment (no font)
        m_fontButton->hide();
        QGroupBox* commentGroup = new QGroupBox(tr("Comment"), this);
        QVBoxLayout* commentLayout = new QVBoxLayout(commentGroup);
        m_textEdit->setPlainText(properties.text);
        m_textEdit->setTabChangesFocus(true);
        commentLayout->addWidget(m_textEdit, 1);
        layout->addWidget(commentGroup, 1);
    }
    else
    {
        m_textEdit->hide();
        m_fontButton->hide();
    }

    // Colors, border and opacity
    QGroupBox* appearanceGroup = new QGroupBox(tr("Appearance"), this);
    appearanceGroup->setLayout(m_appearanceLayout);
    layout->addWidget(appearanceGroup);

    m_textColorButton->setObjectName("textColorButton");
    m_fillColorButton->setObjectName("fillColorButton");
    m_noFillCheckBox->setObjectName("noFillCheckBox");
    m_strokeColorButton->setObjectName("strokeColorButton");
    m_noStrokeCheckBox->setObjectName("noStrokeCheckBox");
    m_borderWidthSpinBox->setObjectName("borderWidthSpinBox");
    m_lineStyleComboBox->setObjectName("lineStyleComboBox");
    m_opacitySlider->setObjectName("opacitySlider");
    m_opacityLabel->setObjectName("opacityLabel");
    m_startLineEndingComboBox->setObjectName("startLineEndingComboBox");
    m_endLineEndingComboBox->setObjectName("endLineEndingComboBox");

    auto addColorRow = [this](const QString& label, PDFColorButton* button, QCheckBox* noneCheckBox, const QColor& color, const QColor& defaultColor)
    {
        button->setColor(color.isValid() ? color : defaultColor);
        QHBoxLayout* rowLayout = new QHBoxLayout();
        rowLayout->addWidget(button);
        if (noneCheckBox)
        {
            noneCheckBox->setChecked(!color.isValid());
            button->setEnabled(color.isValid());
            connect(noneCheckBox, &QCheckBox::toggled, button, &QWidget::setDisabled);
            rowLayout->addWidget(noneCheckBox);
        }
        rowLayout->addStretch(1);
        m_appearanceLayout->addRow(label, rowLayout);
    };

    if (isText)
    {
        addColorRow(tr("Text color"), m_textColorButton, nullptr, properties.textColor, Qt::black);
        connect(m_textColorButton, &PDFColorButton::colorChanged, this, &PDFAnnotationPropertiesDialog::updateTextFont);
    }
    else
    {
        m_textColorButton->hide();
    }

    auto addFillRow = [&]()
    {
        if (supported.testFlag(Property::FillColor) && hasBackground())
        {
            addColorRow(isText ? tr("Background") : tr("Fill"), m_fillColorButton, m_noFillCheckBox, properties.fillColor, Qt::white);
            connect(m_noFillCheckBox, &QCheckBox::toggled, this, &PDFAnnotationPropertiesDialog::updateOpacityRow);
        }
        else
        {
            m_fillColorButton->hide();
            m_noFillCheckBox->hide();
        }
    };

    auto addStrokeRow = [&]()
    {
        if (supported.testFlag(Property::StrokeColor))
        {
            // The border of an inline text can be removed, the line of a shape cannot
            const QString label = isText ? tr("Border") : (isWholeOpacity() ? tr("Color") : tr("Line color"));
            addColorRow(label, m_strokeColorButton, isText ? m_noStrokeCheckBox : nullptr, properties.strokeColor, Qt::black);
            connect(m_noStrokeCheckBox, &QCheckBox::toggled, this, &PDFAnnotationPropertiesDialog::updateBorderRows);
        }
        else
        {
            m_strokeColorButton->hide();
        }
    };

    // An inline text: text color, background, border; the other annotations: color of the line, fill
    if (isText)
    {
        addFillRow();
        addStrokeRow();
    }
    else
    {
        addStrokeRow();
        addFillRow();
    }
    if (!isText || !supported.testFlag(Property::StrokeColor))
    {
        m_noStrokeCheckBox->hide();
    }

    m_borderWidthSpinBox->setRange(0.1, 100.0);
    m_borderWidthSpinBox->setDecimals(1);
    m_borderWidthSpinBox->setSingleStep(0.5);
    m_borderWidthSpinBox->setSuffix(tr(" pt"));
    m_borderWidthSpinBox->setValue(properties.borderWidth > 0.0 ? properties.borderWidth : 1.0);

    const std::array<std::pair<PDFAnnotationBorder::LineStyle, QString>, 4> lineStyles = {
        std::make_pair(PDFAnnotationBorder::LineStyle::Solid, tr("Solid")),
        std::make_pair(PDFAnnotationBorder::LineStyle::Dashed, tr("Dashed")),
        std::make_pair(PDFAnnotationBorder::LineStyle::DashDotted, tr("Dash-Dotted")),
        std::make_pair(PDFAnnotationBorder::LineStyle::Dotted, tr("Dotted"))
    };
    m_lineStyleComboBox->setIconSize(QSize(48, 16));
    for (const auto& lineStyle : lineStyles)
    {
        m_lineStyleComboBox->addItem(PDFAnnotationStyleIcons::createLineStyleIcon(lineStyle.first), lineStyle.second, int(lineStyle.first));
    }
    m_lineStyleComboBox->setCurrentIndex(qMax(m_lineStyleComboBox->findData(int(properties.lineStyle)), 0));

    if (supported.testFlag(Property::BorderWidth))
    {
        m_appearanceLayout->addRow(isText ? tr("Border width") : (isWholeOpacity() ? tr("Width") : tr("Line width")), m_borderWidthSpinBox);
    }
    else
    {
        m_borderWidthSpinBox->hide();
    }

    if (supported.testFlag(Property::LineStyle))
    {
        m_appearanceLayout->addRow(tr("Line style"), m_lineStyleComboBox);
    }
    else
    {
        m_lineStyleComboBox->hide();
    }

    // Start and end of a line (arrows)
    if (supported.testFlag(Property::LineEndings))
    {
        const std::array<std::pair<AnnotationLineEnding, QString>, 10> lineEndings = {
            std::make_pair(AnnotationLineEnding::None, tr("None")),
            std::make_pair(AnnotationLineEnding::OpenArrow, tr("Open arrow")),
            std::make_pair(AnnotationLineEnding::ClosedArrow, tr("Closed arrow")),
            std::make_pair(AnnotationLineEnding::ROpenArrow, tr("Reversed open arrow")),
            std::make_pair(AnnotationLineEnding::RClosedArrow, tr("Reversed closed arrow")),
            std::make_pair(AnnotationLineEnding::Square, tr("Square")),
            std::make_pair(AnnotationLineEnding::Circle, tr("Circle")),
            std::make_pair(AnnotationLineEnding::Diamond, tr("Diamond")),
            std::make_pair(AnnotationLineEnding::Butt, tr("Butt")),
            std::make_pair(AnnotationLineEnding::Slash, tr("Slash"))
        };

        for (QComboBox* comboBox : { m_startLineEndingComboBox, m_endLineEndingComboBox })
        {
            const bool isStart = comboBox == m_startLineEndingComboBox;
            comboBox->setIconSize(QSize(48, 16));
            for (const auto& lineEnding : lineEndings)
            {
                comboBox->addItem(PDFAnnotationStyleIcons::createLineEndingIcon(lineEnding.first, isStart), lineEnding.second, int(lineEnding.first));
            }
            const AnnotationLineEnding lineEnding = isStart ? properties.startLineEnding : properties.endLineEnding;
            comboBox->setCurrentIndex(qMax(comboBox->findData(int(lineEnding)), 0));
        }

        m_appearanceLayout->addRow(tr("Start"), m_startLineEndingComboBox);
        m_appearanceLayout->addRow(tr("End"), m_endLineEndingComboBox);
    }
    else
    {
        m_startLineEndingComboBox->hide();
        m_endLineEndingComboBox->hide();
    }

    // The opacity of an inline text and of a shape is the opacity of its background,
    // the opacity of a pen stroke (of a note, of a text markup) is the opacity of the whole
    if (supported.testFlag(Property::FillOpacity) && (hasBackground() || isWholeOpacity()))
    {
        m_opacitySlider->setRange(0, 100);
        m_opacitySlider->setValue(qRound((isWholeOpacity() ? properties.strokeOpacity : properties.fillOpacity) * 100.0));
        m_opacityLabel->setMinimumWidth(m_opacityLabel->fontMetrics().horizontalAdvance(QStringLiteral("100 %")));
        QHBoxLayout* opacityLayout = new QHBoxLayout();
        opacityLayout->addWidget(m_opacitySlider, 1);
        opacityLayout->addWidget(m_opacityLabel);
        const QString label = isText ? tr("Background opacity") : (isWholeOpacity() ? tr("Opacity") : tr("Fill opacity"));
        m_appearanceLayout->addRow(label, opacityLayout);
        connect(m_opacitySlider, &QSlider::valueChanged, this, &PDFAnnotationPropertiesDialog::updateOpacityLabel);
        updateOpacityLabel();
    }
    else
    {
        m_opacitySlider->hide();
        m_opacityLabel->hide();
    }

    QDialogButtonBox* buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttonBox);

    updateBorderRows();
    updateOpacityRow();
    if (isText)
    {
        updateTextFont();
        m_textEdit->setFocus();
        resize(480, 520);
    }
    else if (supported.testFlag(Property::Comment))
    {
        m_textEdit->setFocus();
        resize(420, 400);
    }
}

PDFAnnotationPropertiesDialog::~PDFAnnotationPropertiesDialog()
{

}

PDFAnnotationProperties PDFAnnotationPropertiesDialog::getProperties() const
{
    using Property = PDFAnnotationProperties::Property;
    const PDFAnnotationProperties::Properties supported = m_properties.supported;

    PDFAnnotationProperties properties = m_properties;
    if (supported.testFlag(Property::Comment))
    {
        properties.text = m_textEdit->toPlainText();
    }
    if (supported.testFlag(Property::Text))
    {
        properties.text = m_textEdit->toPlainText();
        properties.fontFamily = m_fontFamily;
        properties.fontSize = m_fontSize;
        properties.textColor = m_textColorButton->getColor();
        properties.alignment = Qt::Alignment(m_alignmentGroup->checkedId());
    }
    if (supported.testFlag(Property::FillColor) && hasBackground())
    {
        properties.fillColor = m_noFillCheckBox->isChecked() ? QColor() : m_fillColorButton->getColor();
    }
    if (supported.testFlag(Property::StrokeColor))
    {
        properties.strokeColor = m_noStrokeCheckBox->isChecked() ? QColor() : m_strokeColorButton->getColor();
    }
    if (supported.testFlag(Property::BorderWidth))
    {
        properties.borderWidth = m_borderWidthSpinBox->value();
    }
    if (supported.testFlag(Property::LineStyle))
    {
        properties.lineStyle = PDFAnnotationBorder::LineStyle(m_lineStyleComboBox->currentData().toInt());
    }
    if (supported.testFlag(Property::FillOpacity) && (hasBackground() || isWholeOpacity()))
    {
        properties.fillOpacity = m_opacitySlider->value() / 100.0;
        if (isWholeOpacity())
        {
            properties.strokeOpacity = properties.fillOpacity;
        }
    }
    if (supported.testFlag(Property::LineEndings))
    {
        properties.startLineEnding = AnnotationLineEnding(m_startLineEndingComboBox->currentData().toInt());
        properties.endLineEnding = AnnotationLineEnding(m_endLineEndingComboBox->currentData().toInt());
    }
    return properties;
}

void PDFAnnotationPropertiesDialog::setTextFont(const QString& fontFamily, PDFReal fontSize)
{
    if (fontFamily.isEmpty() || fontSize <= 0.0)
    {
        return;
    }

    m_fontFamily = fontFamily;
    m_fontSize = fontSize;
    updateTextFont();
}

void PDFAnnotationPropertiesDialog::onFontButtonClicked()
{
    PDFFontDialog dialog(this);
    dialog.setFontFamily(m_fontFamily);
    dialog.setFontSize(m_fontSize);
    if (dialog.exec() == QDialog::Accepted)
    {
        setTextFont(dialog.getFontFamily(), dialog.getFontSize());
    }
}

void PDFAnnotationPropertiesDialog::updateTextFont()
{
    // The text is shown in its font and its color
    QFont font = m_textEdit->font();
    font.setFamily(m_fontFamily);
    font.setPointSizeF(qBound(6.0, m_fontSize, 48.0));
    m_textEdit->setFont(font);

    QPalette palette = m_textEdit->palette();
    palette.setColor(QPalette::Text, m_textColorButton->getColor());
    m_textEdit->setPalette(palette);

    m_fontButton->setText(tr("%1, %2 pt").arg(m_fontFamily, QLocale().toString(m_fontSize)));
}

void PDFAnnotationPropertiesDialog::updateBorderRows()
{
    // The width and the style of the border are shown, when there is a border
    const bool hasStroke = !m_noStrokeCheckBox->isChecked();
    if (m_appearanceLayout->indexOf(m_borderWidthSpinBox) != -1)
    {
        m_appearanceLayout->setRowVisible(m_borderWidthSpinBox, hasStroke);
    }
    if (m_appearanceLayout->indexOf(m_lineStyleComboBox) != -1)
    {
        m_appearanceLayout->setRowVisible(m_lineStyleComboBox, hasStroke);
    }
}

void PDFAnnotationPropertiesDialog::updateOpacityRow()
{
    // The opacity of the background of a shape cannot be set without background
    if (!isWholeOpacity() && hasBackground())
    {
        m_opacitySlider->setEnabled(!m_noFillCheckBox->isChecked());
    }
}

bool PDFAnnotationPropertiesDialog::isWholeOpacity() const
{
    switch (m_properties.type)
    {
        case AnnotationType::Ink:
        case AnnotationType::Text:
        case AnnotationType::Highlight:
        case AnnotationType::Underline:
        case AnnotationType::StrikeOut:
        case AnnotationType::Squiggly:
        case AnnotationType::FileAttachment:
            return true;

        default:
            return false;
    }
}

bool PDFAnnotationPropertiesDialog::hasBackground() const
{
    switch (m_properties.type)
    {
        case AnnotationType::Line:
            // The interior color of a line fills only its closed line endings
            return false;

        default:
            return m_properties.supported.testFlag(PDFAnnotationProperties::FillColor);
    }
}

void PDFAnnotationPropertiesDialog::updateOpacityLabel()
{
    m_opacityLabel->setText(tr("%1 %").arg(m_opacitySlider->value()));
}

}   // namespace pdf
