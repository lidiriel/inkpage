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

#include "predictivetextsettings.h"
#include "predictivetextservice.h"

#include <QSettings>

namespace pdfplugin
{

QString PredictiveTextSettings::getEffectiveLanguage() const
{
    return language == QLatin1String(AUTOMATIC_LANGUAGE) ? PredictiveTextService::getDefaultLanguage() : language;
}

void PredictiveTextSettings::normalize()
{
    if (!getLanguages().contains(language))
    {
        language = QLatin1String(AUTOMATIC_LANGUAGE);
    }
    minimumLetters = qBound(1, minimumLetters, 10);
    visibleWords = qBound(1, visibleWords, 9);
    maximumWords = qBound(visibleWords, maximumWords, 100);
}

void PredictiveTextSettings::load(QSettings& settings)
{
    const PredictiveTextSettings defaults;

    settings.beginGroup("PredictiveText");
    enabled = settings.value("enabled", defaults.enabled).toBool();
    language = settings.value("language", defaults.language).toString();
    minimumLetters = settings.value("minimumLetters", defaults.minimumLetters).toInt();
    visibleWords = settings.value("visibleWords", defaults.visibleWords).toInt();
    maximumWords = settings.value("maximumWords", defaults.maximumWords).toInt();
    acceptKeys = PredictiveKeyMap::getAcceptKeys(settings.value("acceptKeys", PredictiveKeyMap::getAcceptKeysValue(defaults.acceptKeys)).toString());
    settings.endGroup();

    normalize();
}

void PredictiveTextSettings::save(QSettings& settings) const
{
    settings.beginGroup("PredictiveText");
    settings.setValue("enabled", enabled);
    settings.setValue("language", language);
    settings.setValue("minimumLetters", minimumLetters);
    settings.setValue("visibleWords", visibleWords);
    settings.setValue("maximumWords", maximumWords);
    settings.setValue("acceptKeys", PredictiveKeyMap::getAcceptKeysValue(acceptKeys));
    settings.endGroup();
}

}   // namespace pdfplugin
