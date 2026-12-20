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

#include "predictivetextplugin.h"
#include "predictivetextservice.h"
#include "predictivetextsettingsdialog.h"

#include "pdfdrawwidget.h"

#include <QAction>
#include <QCoreApplication>
#include <QSettings>
#include <QSignalBlocker>

namespace pdfplugin
{

PredictiveTextPlugin::PredictiveTextPlugin() :
    pdf::PDFPlugin(nullptr)
{

}

void PredictiveTextPlugin::setWidget(pdf::PDFWidget* widget)
{
    Q_ASSERT(!m_widget);

    BaseClass::setWidget(widget);

    m_service = new PredictiveTextService(PredictiveTextService::getDefaultDataDirectory(), this);

    m_enableAction = new QAction(tr("&Enable Predictive Text"), this);
    m_enableAction->setObjectName("predictivetextplugin_Enable");
    m_enableAction->setCheckable(true);
    m_enableAction->setStatusTip(tr("Suggest words while an inline text is typed"));

    m_settingsAction = new QAction(tr("&Settings..."), this);
    m_settingsAction->setObjectName("predictivetextplugin_Settings");
    m_settingsAction->setStatusTip(tr("Language of the words, keys, number of words"));

    readSettings();
    m_enableAction->setChecked(m_settings.enabled);
    applySettings();

    connect(m_enableAction, &QAction::toggled, this, &PredictiveTextPlugin::onEnableToggled);
    connect(m_settingsAction, &QAction::triggered, this, &PredictiveTextPlugin::onSettingsTriggered);
}

std::vector<QAction*> PredictiveTextPlugin::getActions() const
{
    return { m_enableAction, m_settingsAction };
}

std::vector<QAction*> PredictiveTextPlugin::getToolbarActions() const
{
    // The plugin has only a menu
    return {};
}

QString PredictiveTextPlugin::getPluginMenuName() const
{
    return tr("&Predictive Text");
}

void PredictiveTextPlugin::onEnableToggled(bool enabled)
{
    m_settings.enabled = enabled;
    applySettings();
    writeSettings();
}

void PredictiveTextPlugin::onSettingsTriggered()
{
    PredictiveTextSettingsDialog dialog(m_settings, m_widget);
    if (dialog.exec() != QDialog::Accepted)
    {
        return;
    }

    m_settings = dialog.getSettings();
    {
        const QSignalBlocker blocker(m_enableAction);
        m_enableAction->setChecked(m_settings.enabled);
    }
    applySettings();
    writeSettings();
}

void PredictiveTextPlugin::applySettings()
{
    m_service->applySettings(m_settings);
}

void PredictiveTextPlugin::readSettings()
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(), QCoreApplication::applicationName());
    m_settings.load(settings);
}

void PredictiveTextPlugin::writeSettings()
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(), QCoreApplication::applicationName());
    m_settings.save(settings);
}

}   // namespace pdfplugin
