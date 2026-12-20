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

#ifndef PREDICTIVETEXTPLUGIN_H
#define PREDICTIVETEXTPLUGIN_H

#include "pdfplugin.h"
#include "predictivetextsettings.h"

namespace pdfplugin
{

class PredictiveTextService;

/// Word completion while an inline text is typed (Tools > Predictive Text).
/// The predictions are off by default.
class PredictiveTextPlugin : public pdf::PDFPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "PDF4QT.PredictiveTextPlugin" FILE "PredictiveTextPlugin.json")

private:
    using BaseClass = pdf::PDFPlugin;

public:
    PredictiveTextPlugin();

    virtual void setWidget(pdf::PDFWidget* widget) override;
    virtual std::vector<QAction*> getActions() const override;
    virtual std::vector<QAction*> getToolbarActions() const override;
    virtual QString getPluginMenuName() const override;

private:
    void onEnableToggled(bool enabled);
    void onSettingsTriggered();
    void applySettings();
    void readSettings();
    void writeSettings();

    QAction* m_enableAction = nullptr;
    QAction* m_settingsAction = nullptr;
    PredictiveTextService* m_service = nullptr;
    PredictiveTextSettings m_settings;
};

}   // namespace pdfplugin

#endif // PREDICTIVETEXTPLUGIN_H
