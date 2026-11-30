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

#ifndef PDFOCRQUICKSETTINGSWIDGET_H
#define PDFOCRQUICKSETTINGSWIDGET_H

#include "pdfviewerglobal.h"
#include "pdfocrquicksettings.h"

#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;

namespace pdf
{
class PDFOCRModelManager;
}

namespace pdfviewer
{

/// Form of the default options of the simplified OCR (page OCR of the options).
/// Only the installed language models are offered; a saved language, whose model
/// is not installed (any more), is kept and a warning is shown.
class PDF4QTLIBGUILIBSHARED_EXPORT PDFOCRQuickSettingsWidget : public QWidget
{
    Q_OBJECT

public:
    explicit PDFOCRQuickSettingsWidget(QWidget* parent);

    void setSettings(const PDFOCRQuickSettings& settings);
    PDFOCRQuickSettings getSettings() const;

    /// Rescans the installed language models (after the management of the languages)
    void refreshModels();

    /// Returns the warning shown under the form (empty, if there is none)
    QString getWarning() const;

signals:
    void settingsChanged();

private:
    static constexpr const char* ENGINE_ID = "tesseract";

    void fillLanguageComboBoxes();
    void selectLanguage(QComboBox* comboBox, const QString& language);
    void updateWarning();
    void onChanged();

    QString getLanguageText(const QString& language) const;
    QString getResolvedAutomaticLanguage() const;
    pdf::PDFOCRModelProfile getProfile() const;

    pdf::PDFOCRModelManager* m_modelManager;
    QComboBox* m_language1ComboBox;
    QComboBox* m_language2ComboBox;
    QComboBox* m_profileComboBox;
    QComboBox* m_pageSizeComboBox;
    QComboBox* m_resolutionComboBox;
    QComboBox* m_pagesComboBox;
    QCheckBox* m_autoOrientationCheckBox;
    QCheckBox* m_deskewCheckBox;
    QCheckBox* m_compressImagesCheckBox;
    QLabel* m_warningLabel;
    bool m_isUpdating;
};

}   // namespace pdfviewer

#endif // PDFOCRQUICKSETTINGSWIDGET_H
