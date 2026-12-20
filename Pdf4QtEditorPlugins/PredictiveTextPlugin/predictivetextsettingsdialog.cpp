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

#include "predictivetextsettingsdialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace pdfplugin
{

PredictiveTextSettingsDialog::PredictiveTextSettingsDialog(const PredictiveTextSettings& settings, QWidget* parent) :
    QDialog(parent)
{
    setWindowTitle(tr("Predictive Text Settings"));
    setObjectName("predictiveTextSettingsDialog");

    m_enabledCheckBox = new QCheckBox(tr("&Suggest words while an inline text is typed"), this);
    m_enabledCheckBox->setObjectName("enabledCheckBox");

    m_languageComboBox = new QComboBox(this);
    m_languageComboBox->setObjectName("languageComboBox");
    m_languageComboBox->addItem(tr("Language of the interface"), QString::fromLatin1(PredictiveTextSettings::AUTOMATIC_LANGUAGE));
    m_languageComboBox->addItem(tr("French"), QStringLiteral("fr_FR"));
    m_languageComboBox->addItem(tr("English"), QStringLiteral("en_US"));

    m_minimumLettersSpinBox = new QSpinBox(this);
    m_minimumLettersSpinBox->setObjectName("minimumLettersSpinBox");
    m_minimumLettersSpinBox->setRange(1, 10);

    m_visibleWordsSpinBox = new QSpinBox(this);
    m_visibleWordsSpinBox->setObjectName("visibleWordsSpinBox");
    m_visibleWordsSpinBox->setRange(1, 9);
    m_visibleWordsSpinBox->setToolTip(tr("Alt+1 to Alt+9 pick one of the visible words"));

    m_maximumWordsSpinBox = new QSpinBox(this);
    m_maximumWordsSpinBox->setObjectName("maximumWordsSpinBox");
    m_maximumWordsSpinBox->setRange(1, 100);
    m_maximumWordsSpinBox->setToolTip(tr("The other words are reached with the arrow keys and Page Up / Page Down"));

    m_acceptKeysComboBox = new QComboBox(this);
    m_acceptKeysComboBox->setObjectName("acceptKeysComboBox");
    m_acceptKeysComboBox->addItem(tr("Enter"), int(PredictiveKeyMap::AcceptKeys::Enter));
    m_acceptKeysComboBox->addItem(tr("Tab"), int(PredictiveKeyMap::AcceptKeys::Tab));
    m_acceptKeysComboBox->addItem(tr("Tab or Enter"), int(PredictiveKeyMap::AcceptKeys::TabOrEnter));

    // The list shows at least the visible words
    connect(m_visibleWordsSpinBox, &QSpinBox::valueChanged, this, [this](int value) { m_maximumWordsSpinBox->setMinimum(value); });

    QFormLayout* formLayout = new QFormLayout();
    formLayout->addRow(tr("&Language:"), m_languageComboBox);
    formLayout->addRow(tr("Letters typed &before the suggestions:"), m_minimumLettersSpinBox);
    formLayout->addRow(tr("&Visible words:"), m_visibleWordsSpinBox);
    formLayout->addRow(tr("&Words in the list:"), m_maximumWordsSpinBox);
    formLayout->addRow(tr("&Key putting the word in the text:"), m_acceptKeysComboBox);

    QDialogButtonBox* buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::RestoreDefaults, this);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttonBox->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, this, [this]()
    {
        // The defaults, but the predictions stay on or off
        PredictiveTextSettings defaults;
        defaults.enabled = m_enabledCheckBox->isChecked();
        setSettings(defaults);
    });

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->addWidget(m_enabledCheckBox);
    layout->addLayout(formLayout);
    layout->addWidget(buttonBox);

    setSettings(settings);
}

void PredictiveTextSettingsDialog::setSettings(const PredictiveTextSettings& settings)
{
    PredictiveTextSettings normalized = settings;
    normalized.normalize();

    m_enabledCheckBox->setChecked(normalized.enabled);
    m_languageComboBox->setCurrentIndex(qMax(m_languageComboBox->findData(normalized.language), 0));
    m_minimumLettersSpinBox->setValue(normalized.minimumLetters);
    m_visibleWordsSpinBox->setValue(normalized.visibleWords);
    m_maximumWordsSpinBox->setValue(normalized.maximumWords);
    m_acceptKeysComboBox->setCurrentIndex(qMax(m_acceptKeysComboBox->findData(int(normalized.acceptKeys)), 0));
}

PredictiveTextSettings PredictiveTextSettingsDialog::getSettings() const
{
    PredictiveTextSettings settings;
    settings.enabled = m_enabledCheckBox->isChecked();
    settings.language = m_languageComboBox->currentData().toString();
    settings.minimumLetters = m_minimumLettersSpinBox->value();
    settings.visibleWords = m_visibleWordsSpinBox->value();
    settings.maximumWords = m_maximumWordsSpinBox->value();
    settings.acceptKeys = static_cast<PredictiveKeyMap::AcceptKeys>(m_acceptKeysComboBox->currentData().toInt());
    settings.normalize();
    return settings;
}

}   // namespace pdfplugin
