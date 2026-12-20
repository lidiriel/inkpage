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

#ifndef PREDICTIVETEXTSETTINGSDIALOG_H
#define PREDICTIVETEXTSETTINGSDIALOG_H

#include "predictivetextsettings.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QSpinBox;

namespace pdfplugin
{

/// Settings of the Predictive Text plugin (Tools > Predictive Text > Settings...)
class PredictiveTextSettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit PredictiveTextSettingsDialog(const PredictiveTextSettings& settings, QWidget* parent);

    /// Settings chosen in the dialog
    PredictiveTextSettings getSettings() const;

private:
    void setSettings(const PredictiveTextSettings& settings);

    QCheckBox* m_enabledCheckBox = nullptr;
    QComboBox* m_languageComboBox = nullptr;
    QSpinBox* m_minimumLettersSpinBox = nullptr;
    QSpinBox* m_visibleWordsSpinBox = nullptr;
    QSpinBox* m_maximumWordsSpinBox = nullptr;
    QComboBox* m_acceptKeysComboBox = nullptr;
};

}   // namespace pdfplugin

#endif // PREDICTIVETEXTSETTINGSDIALOG_H
