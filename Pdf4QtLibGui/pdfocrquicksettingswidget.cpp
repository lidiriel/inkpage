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

#include "pdfocrquicksettingswidget.h"
#include "pdfocrdocumentdialog.h"
#include "pdfocrmodelmanager.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QVBoxLayout>

#include <algorithm>

#include "pdfdbgheap.h"

namespace pdfviewer
{

PDFOCRQuickSettingsWidget::PDFOCRQuickSettingsWidget(QWidget* parent) :
    QWidget(parent),
    m_modelManager(new pdf::PDFOCRModelManager(this)),
    m_language1ComboBox(new QComboBox(this)),
    m_language2ComboBox(new QComboBox(this)),
    m_profileComboBox(new QComboBox(this)),
    m_pageSizeComboBox(new QComboBox(this)),
    m_resolutionComboBox(new QComboBox(this)),
    m_pagesComboBox(new QComboBox(this)),
    m_autoOrientationCheckBox(new QCheckBox(tr("Turn the pages to their reading orientation"), this)),
    m_deskewCheckBox(new QCheckBox(tr("Straighten the skewed pages (deskew)"), this)),
    m_compressImagesCheckBox(new QCheckBox(tr("Compress the scanned images without loss"), this)),
    m_warningLabel(new QLabel(this)),
    m_isUpdating(false)
{
    m_modelManager->refresh();

    m_language1ComboBox->setObjectName("ocrQuickLanguage1ComboBox");
    m_language2ComboBox->setObjectName("ocrQuickLanguage2ComboBox");
    m_profileComboBox->setObjectName("ocrQuickProfileComboBox");
    m_pageSizeComboBox->setObjectName("ocrQuickPageSizeComboBox");
    m_resolutionComboBox->setObjectName("ocrQuickResolutionComboBox");
    m_pagesComboBox->setObjectName("ocrQuickPagesComboBox");
    m_autoOrientationCheckBox->setObjectName("ocrQuickAutoOrientationCheckBox");
    m_deskewCheckBox->setObjectName("ocrQuickDeskewCheckBox");
    m_compressImagesCheckBox->setObjectName("ocrQuickCompressImagesCheckBox");
    m_warningLabel->setObjectName("ocrQuickWarningLabel");

    for (const pdf::PDFOCRModelProfile profile : pdf::PDFOCRConfiguration::getProfiles())
    {
        m_profileComboBox->addItem(pdf::PDFOCRConfiguration::getProfileName(profile), int(profile));
    }
    m_profileComboBox->setToolTip(tr("Fast models come from the system packages (tesseract-ocr-*) and need no download. Quality models are larger and slower; they are not always better."));

    for (const PDFOCRQuickSettings::PageSize pageSize : PDFOCRQuickSettings::getPageSizes())
    {
        m_pageSizeComboBox->addItem(PDFOCRQuickSettings::getPageSizeName(pageSize), int(pageSize));
    }
    m_pageSizeComboBox->setToolTip(tr("Paper of the scanned pages. It sets the size of the text for the recognition when the page size saved by the scanner is wrong; the pages themselves are not resized."));

    for (const int dpi : PDFOCRQuickSettings::getResolutions())
    {
        m_resolutionComboBox->addItem(tr("%1 DPI").arg(dpi), dpi);
    }
    m_resolutionComboBox->setToolTip(tr("Resolution at which the pages are rendered for the recognition. 300 DPI suits most documents; use more for small text."));

    m_pagesComboBox->addItem(tr("All pages"), int(PDFOCRQuickSettings::PageScope::AllPages));
    m_pagesComboBox->addItem(tr("Current page"), int(PDFOCRQuickSettings::PageScope::CurrentPage));

    m_language2ComboBox->setToolTip(tr("Second language of the documents, for example English in French documents."));

    m_warningLabel->setWordWrap(true);
    m_warningLabel->setStyleSheet(QStringLiteral("color: #c01c28;"));
    m_warningLabel->hide();

    QLabel* noteLabel = new QLabel(tr("Edit > Recognize Text uses these options without a dialog. The pages which already contain text are skipped. Edit > Recognize Text (Advanced) offers all the options and the review of the text."), this);
    noteLabel->setWordWrap(true);

    QFormLayout* formLayout = new QFormLayout();
    formLayout->addRow(tr("Language 1"), m_language1ComboBox);
    formLayout->addRow(tr("Language 2"), m_language2ComboBox);
    formLayout->addRow(tr("Model quality"), m_profileComboBox);
    formLayout->addRow(tr("Page size"), m_pageSizeComboBox);
    formLayout->addRow(tr("Resolution"), m_resolutionComboBox);
    formLayout->addRow(tr("Pages"), m_pagesComboBox);
    formLayout->addRow(QString(), m_autoOrientationCheckBox);
    formLayout->addRow(QString(), m_deskewCheckBox);
    formLayout->addRow(QString(), m_compressImagesCheckBox);

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(noteLabel);
    layout->addLayout(formLayout);
    layout->addWidget(m_warningLabel);

    fillLanguageComboBoxes();
    setSettings(PDFOCRQuickSettings());

    for (QComboBox* comboBox : { m_language1ComboBox, m_language2ComboBox, m_pageSizeComboBox, m_resolutionComboBox, m_pagesComboBox })
    {
        connect(comboBox, &QComboBox::currentIndexChanged, this, &PDFOCRQuickSettingsWidget::onChanged);
    }
    for (QCheckBox* checkBox : { m_autoOrientationCheckBox, m_deskewCheckBox, m_compressImagesCheckBox })
    {
        connect(checkBox, &QCheckBox::toggled, this, &PDFOCRQuickSettingsWidget::onChanged);
    }
    connect(m_profileComboBox, &QComboBox::currentIndexChanged, this, [this]()
    {
        // The languages offered depend on the installed models of the profile
        fillLanguageComboBoxes();
        onChanged();
    });
}

void PDFOCRQuickSettingsWidget::setSettings(const PDFOCRQuickSettings& settings)
{
    {
        const bool wasUpdating = m_isUpdating;
        m_isUpdating = true;

        m_profileComboBox->setCurrentIndex(qMax(0, m_profileComboBox->findData(int(settings.profile))));
        fillLanguageComboBoxes();
        selectLanguage(m_language1ComboBox, settings.language1);
        selectLanguage(m_language2ComboBox, settings.language2);
        m_pageSizeComboBox->setCurrentIndex(qMax(0, m_pageSizeComboBox->findData(int(settings.pageSize))));

        int resolutionIndex = m_resolutionComboBox->findData(settings.dpi);
        if (resolutionIndex < 0)
        {
            // A resolution set outside of the options (settings file) is kept
            m_resolutionComboBox->addItem(tr("%1 DPI").arg(settings.dpi), settings.dpi);
            resolutionIndex = m_resolutionComboBox->count() - 1;
        }
        m_resolutionComboBox->setCurrentIndex(resolutionIndex);

        m_pagesComboBox->setCurrentIndex(qMax(0, m_pagesComboBox->findData(int(settings.pages))));
        m_autoOrientationCheckBox->setChecked(settings.autoOrientation);
        m_deskewCheckBox->setChecked(settings.deskew);
        m_compressImagesCheckBox->setChecked(settings.compressImages);

        m_isUpdating = wasUpdating;
    }

    updateWarning();
}

PDFOCRQuickSettings PDFOCRQuickSettingsWidget::getSettings() const
{
    PDFOCRQuickSettings settings;
    settings.language1 = m_language1ComboBox->currentData().toString();
    settings.language2 = m_language2ComboBox->currentData().toString();
    settings.profile = getProfile();
    settings.pageSize = PDFOCRQuickSettings::PageSize(m_pageSizeComboBox->currentData().toInt());
    settings.dpi = m_resolutionComboBox->currentData().toInt();
    settings.pages = PDFOCRQuickSettings::PageScope(m_pagesComboBox->currentData().toInt());
    settings.autoOrientation = m_autoOrientationCheckBox->isChecked();
    settings.deskew = m_deskewCheckBox->isChecked();
    settings.compressImages = m_compressImagesCheckBox->isChecked();
    return settings;
}

void PDFOCRQuickSettingsWidget::refreshModels()
{
    const PDFOCRQuickSettings settings = getSettings();
    m_modelManager->refresh();
    setSettings(settings);
}

QString PDFOCRQuickSettingsWidget::getWarning() const
{
    return m_warningLabel->isHidden() ? QString() : m_warningLabel->text();
}

void PDFOCRQuickSettingsWidget::fillLanguageComboBoxes()
{
    const QString language1 = m_language1ComboBox->currentData().toString();
    const QString language2 = m_language2ComboBox->currentData().toString();
    const bool hadItems = m_language1ComboBox->count() > 0;

    const bool wasUpdating = m_isUpdating;
    m_isUpdating = true;

    m_language1ComboBox->clear();
    m_language2ComboBox->clear();

    m_language1ComboBox->addItem(tr("Automatic: %1").arg(getLanguageText(getResolvedAutomaticLanguage())), QString());
    m_language1ComboBox->setItemData(0, tr("The language of the user interface, when its model is installed, English otherwise."), Qt::ToolTipRole);
    m_language2ComboBox->addItem(tr("None"), QString());

    std::vector<pdf::PDFOCRModelInfo> models = m_modelManager->getUsableLanguageModels(QString::fromLatin1(ENGINE_ID), getProfile(), false);
    QStringList languages;
    for (const pdf::PDFOCRModelInfo& model : models)
    {
        if (!languages.contains(model.language))
        {
            languages << model.language;
        }
    }

    // Sorted by the displayed name
    std::vector<std::pair<QString, QString>> items;
    for (const QString& language : languages)
    {
        items.emplace_back(getLanguageText(language), language);
    }
    std::sort(items.begin(), items.end(), [](const auto& left, const auto& right) { return QString::localeAwareCompare(left.first, right.first) < 0; });

    for (const auto& item : items)
    {
        m_language1ComboBox->addItem(item.first, item.second);
        m_language2ComboBox->addItem(item.first, item.second);
    }

    if (hadItems)
    {
        selectLanguage(m_language1ComboBox, language1);
        selectLanguage(m_language2ComboBox, language2);
    }

    m_isUpdating = wasUpdating;
}

void PDFOCRQuickSettingsWidget::selectLanguage(QComboBox* comboBox, const QString& language)
{
    int index = comboBox->findData(language);
    if (index < 0)
    {
        // The model is not installed (any more): the language is kept, so the settings
        // are not changed silently, and a warning is shown
        comboBox->addItem(tr("%1 - not installed").arg(getLanguageText(language)), language);
        index = comboBox->count() - 1;
    }
    comboBox->setCurrentIndex(index);
}

void PDFOCRQuickSettingsWidget::updateWarning()
{
    const PDFOCRQuickSettings settings = getSettings();
    const QString engineId = QString::fromLatin1(ENGINE_ID);

    QStringList warnings;
    QStringList missing;
    for (const QString& language : settings.getLanguages([this, &engineId](const QString& language) { return m_modelManager->isLanguageUsable(engineId, language, getProfile()); }))
    {
        if (!m_modelManager->isLanguageUsable(engineId, language, settings.profile))
        {
            missing << getLanguageText(language);
        }
    }
    if (!missing.isEmpty())
    {
        warnings << tr("The language model is not installed for the quality \"%1\": %2. Install it with Manage Languages (or the tesseract-ocr-* system packages for the Fast models).")
                        .arg(pdf::PDFOCRConfiguration::getProfileName(settings.profile), missing.join(QStringLiteral(", ")));
    }
    if (settings.autoOrientation && !m_modelManager->isOrientationDataUsable(engineId, settings.profile))
    {
        warnings << tr("The orientation data are not installed (system package tesseract-ocr-osd): the orientation of the pages is not detected.");
    }

    m_warningLabel->setText(warnings.join(QStringLiteral("\n")));
    m_warningLabel->setVisible(!warnings.isEmpty());
}

void PDFOCRQuickSettingsWidget::onChanged()
{
    if (m_isUpdating)
    {
        return;
    }

    updateWarning();
    Q_EMIT settingsChanged();
}

QString PDFOCRQuickSettingsWidget::getLanguageText(const QString& language) const
{
    const QString name = m_modelManager->getLanguageName(QString::fromLatin1(ENGINE_ID), language);
    return (name.isEmpty() || name == language) ? language : QStringLiteral("%1 (%2)").arg(name, language);
}

QString PDFOCRQuickSettingsWidget::getResolvedAutomaticLanguage() const
{
    const QString suggestion = PDFOCRDocumentDialog::getLanguageSuggestion();
    return m_modelManager->isLanguageUsable(QString::fromLatin1(ENGINE_ID), suggestion, getProfile()) ? suggestion : QStringLiteral("eng");
}

pdf::PDFOCRModelProfile PDFOCRQuickSettingsWidget::getProfile() const
{
    return m_profileComboBox->count() > 0 ? pdf::PDFOCRModelProfile(m_profileComboBox->currentData().toInt()) : pdf::PDFOCRModelProfile::Fast;
}

}   // namespace pdfviewer
