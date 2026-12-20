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

#ifndef PREDICTIVEENGINE_H
#define PREDICTIVEENGINE_H

#include "predictivegrammar.h"
#include "predictivewordlist.h"

#include <QHash>
#include <QString>
#include <QStringList>

#include <memory>
#include <utility>

namespace pdfplugin
{

/// Turns the word being typed into suggestions of full words (port of engine.py
/// of Predictive Writer). Every suggestion starts with exactly the characters
/// typed by the user, so only the end of the suggestion is inserted.
///
/// The word lists are loaded by \ref loadWordList (in a background thread) and
/// given to the engine by \ref setWordList. Without the word list of a language,
/// there are no suggestions for this language.
class PredictiveEngine
{
public:
    /// Loads the word list of a language from the data directory: the file
    /// "<language>.words.tsv" and, if it exists, "<language>.elisions.tsv".
    /// It does not use the engine, it can be called from any thread.
    /// \returns The word list, or nullptr if the file cannot be read
    static std::shared_ptr<const PredictiveWordList> loadWordList(const QString& dataDirectory, const QString& language, QString* errorMessage = nullptr);

    void setWordList(const QString& language, std::shared_ptr<const PredictiveWordList> wordList);
    const PredictiveWordList* getWordList(const QString& language) const;
    bool isLoaded(const QString& language) const { return getWordList(language) != nullptr; }

    /// Letters typed before the words are suggested (3 by default)
    int getMinimumPrefix() const { return m_minimumPrefix; }
    void setMinimumPrefix(int minimumPrefix) { m_minimumPrefix = minimumPrefix; }

    /// Number of suggestions returned at most
    int getMaximumSuggestions() const { return m_maximumSuggestions; }
    void setMaximumSuggestions(int maximumSuggestions) { m_maximumSuggestions = maximumSuggestions; }

    /// Letters a suggestion must add (1 by default: "je mang" gives "mange")
    int getMinimumCompletion() const { return m_minimumCompletion; }
    void setMinimumCompletion(int minimumCompletion) { m_minimumCompletion = minimumCompletion; }

    /// Returns the completions of the prefix, best first.
    /// \param prefix Part of the word on the left of the cursor
    /// \param context Previous words, oldest first (French verb agreement)
    /// \param language Language, such as "fr_FR"
    /// \param apostrophe Apostrophe used in the suggestions, when the prefix has
    ///        none (U+2019 when the text uses typographic apostrophes)
    /// \returns Full words starting with the prefix exactly as typed
    QStringList suggest(const QString& prefix, const QStringList& context, const QString& language, QChar apostrophe = QLatin1Char('\'')) const;

    /// True, if the prefix is long enough to be completed: at least the minimum
    /// number of letters, or any elided word ("j'", "l'a") when the word list has
    /// grammar data
    bool completes(const QString& prefix, const QString& language) const;

    /// Splits an elided word: "l'arb" gives "l'" and "arb", a prefix without
    /// elided word gives an empty string and the prefix (French only)
    static std::pair<QString, QString> splitElision(const QString& prefix, const QString& language);

    /// Splits the text on the left of the cursor (from the start of its
    /// paragraph) into the word being typed and the previous words.
    /// A word is made of letters and digits, joined by apostrophes or hyphens
    /// ("aujourd'hui", "peut-être", "l'arbre"); a joiner at the end is kept, so
    /// "l'" or "peut-" is a prefix while it is typed.
    /// \param textBeforeCursor Text from the start of the paragraph to the cursor
    /// \param maximumContext Number of previous words returned at most
    /// \returns The word on the left of the cursor (empty if there is none) and
    ///          the previous words, oldest first
    static std::pair<QString, QStringList> extractContext(const QString& textBeforeCursor, int maximumContext = 3);

    /// True, if the character can be a part of a word (letter, digit, apostrophe, hyphen)
    static bool isWordCharacter(QChar character);

    /// Grammatical expectation for the word being typed (French data only)
    static PredictiveGrammar::Expectation expectation(const QStringList& context, const QString& head, const PredictiveWordList* wordList);

private:
    QHash<QString, std::shared_ptr<const PredictiveWordList>> m_wordLists;
    int m_minimumPrefix = 3;
    int m_maximumSuggestions = 5;
    int m_minimumCompletion = 1;
};

}   // namespace pdfplugin

#endif // PREDICTIVEENGINE_H
