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

#include <QAction>
#include <QCoreApplication>
#include <QSettings>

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
    m_enableAction->setStatusTip(tr("Suggest words while an inline text is typed (Enter puts the highlighted word in the text)"));

    readSettings();
    connect(m_enableAction, &QAction::toggled, this, &PredictiveTextPlugin::onEnableToggled);
}

std::vector<QAction*> PredictiveTextPlugin::getActions() const
{
    return { m_enableAction };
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
    m_service->setEnabled(enabled);
    writeSettings();
}

void PredictiveTextPlugin::readSettings()
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(), QCoreApplication::applicationName());

    settings.beginGroup("PredictiveText");
    const bool enabled = settings.value("enabled", false).toBool();
    settings.endGroup();

    m_enableAction->setChecked(enabled);
    m_service->setEnabled(enabled);
}

void PredictiveTextPlugin::writeSettings()
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(), QCoreApplication::applicationName());

    settings.beginGroup("PredictiveText");
    settings.setValue("enabled", m_enableAction->isChecked());
    settings.endGroup();
}

}   // namespace pdfplugin
