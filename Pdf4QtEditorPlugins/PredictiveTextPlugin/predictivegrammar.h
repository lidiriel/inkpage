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

#ifndef PREDICTIVEGRAMMAR_H
#define PREDICTIVEGRAMMAR_H

#include <QString>
#include <QStringList>

namespace pdfplugin
{

/// French grammar hints for the ranking of the suggestions (port of grammar.py
/// of Predictive Writer). Two kinds of information come with each word form of
/// the word list (bit masks, generated from the Hunspell dictionary):
///
/// - verb bits: person and number of a conjugated form, infinitive, past
///   participle, present participle;
/// - elision bits: which elided words (l', j', qu'...) may precede the word.
///
/// \ref expectation looks at the words before the cursor and tells which verb
/// form is likely next: a form agreeing with a subject pronoun (nous: first
/// person plural), a past participle after avoir/être, or an infinitive after
/// a modal verb or a preposition. Words matching the expectation are moved up,
/// nothing is removed.
class PredictiveGrammar
{
public:
    enum VerbBit : int
    {
        P1SG = 1 << 0,
        P2SG = 1 << 1,
        P3SG = 1 << 2,
        P1PL = 1 << 3,
        P2PL = 1 << 4,
        P3PL = 1 << 5,
        Persons = P1SG | P2SG | P3SG | P1PL | P2PL | P3PL,
        Infinitive = 1 << 6,
        PastParticiple = 1 << 7,
        PresentParticiple = 1 << 8
    };

    /// Verb bits a word should have to fit the context (0: no expectation)
    struct Expectation
    {
        int bits = 0;
        QString reason;
    };

    /// Elided words, in the order of their bits (l' is 1, d' is 2, qu' is 4...)
    static const QStringList& getElisions();

    /// Bit of an elided word ("L’" or "l'"), 0 if it is not an elided word
    static int getElisionBit(const QString& head);

    /// Normalized elided word: "L’" gives "l'"
    static QString getElisionKey(const QString& head);

    /// True, if an elided word (l', j'...) may precede the word
    static bool canElide(const QString& word);

    /// Splits the elided words: "j'ai" gives "j'" and "ai" (lowercase, ' only)
    static QStringList splitElisions(const QStringList& words);

    /// Which verb form fits after the context (previous words, oldest first)
    static Expectation expectation(const QStringList& context);

    /// Sort group of a word: 0 fits, 1 neutral, 2 conflicts with the context
    static int agreementGroup(int verbBits, const Expectation& expected);
};

}   // namespace pdfplugin

#endif // PREDICTIVEGRAMMAR_H
