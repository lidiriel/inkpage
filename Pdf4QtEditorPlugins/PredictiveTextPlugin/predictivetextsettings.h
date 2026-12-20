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

#ifndef PREDICTIVETEXTSETTINGS_H
#define PREDICTIVETEXTSETTINGS_H

#include "predictivekeymap.h"

#include <QString>
#include <QStringList>

class QSettings;

namespace pdfplugin
{

/// Settings of the Predictive Text plugin (group "PredictiveText" of the
/// settings of the application)
struct PredictiveTextSettings
{
    /// Value of \ref language: the language of the interface (French, else English)
    static constexpr const char* AUTOMATIC_LANGUAGE = "auto";

    bool enabled = false;
    QString language = QLatin1String(AUTOMATIC_LANGUAGE); ///< "auto", "fr_FR" or "en_US"
    int minimumLetters = 3;   ///< Letters typed before the words are suggested (1 to 10)
    int visibleWords = 6;     ///< Rows visible in the list (1 to 9: Alt+1...Alt+9)
    int maximumWords = 30;    ///< Words in the list, reached by scrolling (visible words to 100)
    PredictiveKeyMap::AcceptKeys acceptKeys = PredictiveKeyMap::AcceptKeys::Enter;

    /// Languages with a word list
    static QStringList getLanguages() { return { QStringLiteral("fr_FR"), QStringLiteral("en_US") }; }

    /// Language of the word list: the language of the interface for "auto"
    QString getEffectiveLanguage() const;

    /// Values brought into their ranges (an unknown language is "auto")
    void normalize();

    void load(QSettings& settings);
    void save(QSettings& settings) const;

    bool operator==(const PredictiveTextSettings&) const = default;
};

}   // namespace pdfplugin

#endif // PREDICTIVETEXTSETTINGS_H
