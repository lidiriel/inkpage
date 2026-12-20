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

#include "predictiveengine.h"

#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <unordered_set>

namespace pdfplugin
{

static constexpr QChar TYPOGRAPHIC_APOSTROPHE = QChar(0x2019);

/// True, if the text has cased letters and all of them are uppercase (as str.isupper())
static bool isUpperCase(const QString& text)
{
    bool hasUpper = false;
    for (const QChar c : text)
    {
        if (c.isLower() || c.isTitleCase())
        {
            return false;
        }
        hasUpper = hasUpper || c.isUpper();
    }
    return hasUpper;
}

std::shared_ptr<const PredictiveWordList> PredictiveEngine::loadWordList(const QString& dataDirectory, const QString& language, QString* errorMessage)
{
    const QDir directory(dataDirectory);
    auto wordList = std::make_shared<PredictiveWordList>();
    if (!wordList->load(directory.filePath(language + QStringLiteral(".words.tsv")), errorMessage))
    {
        return nullptr;
    }

    const QString pairs = directory.filePath(language + QStringLiteral(".elisions.tsv"));
    if (QFile::exists(pairs))
    {
        wordList->loadElisionPairs(pairs);
    }
    wordList->prepareElisions();
    return wordList;
}

void PredictiveEngine::setWordList(const QString& language, std::shared_ptr<const PredictiveWordList> wordList)
{
    m_wordLists.insert(language, std::move(wordList));
}

const PredictiveWordList* PredictiveEngine::getWordList(const QString& language) const
{
    auto it = m_wordLists.constFind(language);
    return it != m_wordLists.cend() ? it.value().get() : nullptr;
}

std::pair<QString, QString> PredictiveEngine::splitElision(const QString& prefix, const QString& language)
{
    static const QRegularExpression french(QStringLiteral("^((?:jusqu|lorsqu|puisqu|quoiqu|qu|[cdjlmnst])['’])(.*)$"),
                                           QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);

    if (language.startsWith(QLatin1String("fr")))
    {
        const QRegularExpressionMatch match = french.match(prefix);
        if (match.hasMatch())
        {
            return { match.captured(1), match.captured(2) };
        }
    }
    return { QString(), prefix };
}

std::pair<QString, QStringList> PredictiveEngine::extractContext(const QString& textBeforeCursor, int maximumContext)
{
    // Joiners: ASCII and typographic apostrophes, hyphen-minus and non-breaking hyphen
    static const QString word = QStringLiteral("[\\p{L}\\p{N}]+(?:['\u2019\\-\u2011][\\p{L}\\p{N}]+)*['\u2019\\-\u2011]?");
    static const QRegularExpression wordExpression(word);
    static const QRegularExpression trailingWordExpression(QStringLiteral("(?:%1)$").arg(word));

    // A word and a few words of context are enough
    const QString text = textBeforeCursor.right(200);

    QString prefix;
    QString rest = text;
    const QRegularExpressionMatch match = trailingWordExpression.match(text);
    if (match.hasMatch())
    {
        prefix = match.captured(0);
        rest = text.left(match.capturedStart(0));
    }

    QStringList context;
    if (maximumContext > 0)
    {
        QRegularExpressionMatchIterator it = wordExpression.globalMatch(rest);
        while (it.hasNext())
        {
            context << it.next().captured(0);
        }
        if (context.size() > maximumContext)
        {
            context = context.mid(context.size() - maximumContext);
        }
    }
    return { prefix, context };
}

bool PredictiveEngine::isWordCharacter(QChar character)
{
    return character.isLetterOrNumber() || character == QLatin1Char('\'') || character == TYPOGRAPHIC_APOSTROPHE || character == QLatin1Char('-');
}

PredictiveGrammar::Expectation PredictiveEngine::expectation(const QStringList& context, const QString& head, const PredictiveWordList* wordList)
{
    if (!wordList || !wordList->hasGrammar())
    {
        return PredictiveGrammar::Expectation();
    }

    QStringList words = context;
    if (!head.isEmpty())
    {
        words << head;
    }
    return PredictiveGrammar::expectation(words);
}

bool PredictiveEngine::completes(const QString& prefix, const QString& language) const
{
    const auto [head, stem] = splitElision(prefix, language);
    if (stem.size() >= m_minimumPrefix)
    {
        return true;
    }

    const PredictiveWordList* wordList = getWordList(language);
    return !head.isEmpty() && wordList && wordList->hasGrammar();
}

QStringList PredictiveEngine::suggest(const QString& prefix, const QStringList& context, const QString& language, QChar apostrophe) const
{
    const PredictiveWordList* wordList = getWordList(language);
    if (!wordList)
    {
        return {};
    }

    if (prefix.contains(QLatin1Char('\'')) || prefix.contains(TYPOGRAPHIC_APOSTROPHE))
    {
        apostrophe = prefix.contains(TYPOGRAPHIC_APOSTROPHE) ? TYPOGRAPHIC_APOSTROPHE : QLatin1Char('\'');
    }

    const auto [head, stem] = splitElision(prefix, language);
    const int elisionBit = (!head.isEmpty() && wordList->hasGrammar()) ? PredictiveGrammar::getElisionBit(head) : 0;

    // After an elided word with grammar data ("j'", "l'a"), the words are
    // suggested at once: the elided word narrows the candidates
    if (stem.size() < m_minimumPrefix && !elisionBit)
    {
        return {};
    }

    const bool isUpper = stem.size() >= 2 && isUpperCase(stem);
    const PredictiveGrammar::Expectation expected = expectation(context, head, wordList);

    // The agreeing forms are searched separately below, so a small pool of the
    // most frequent words is enough for the others
    std::vector<int> pool = wordList->candidates(stem, m_maximumSuggestions * 3, elisionBit);
    if (expected.bits)
    {
        // The most frequent agreeing forms, even if they are rarer than the others
        std::vector<int> agreeing = wordList->candidates(stem, m_maximumSuggestions, elisionBit, expected.bits);
        const std::unordered_set<int> first(agreeing.cbegin(), agreeing.cend());
        for (int index : pool)
        {
            if (!first.count(index))
            {
                agreeing.push_back(index);
            }
        }
        pool = std::move(agreeing);

        // The frequency order is kept in each group
        std::stable_sort(pool.begin(), pool.end(), [wordList, &expected](int left, int right)
        {
            return PredictiveGrammar::agreementGroup(wordList->getVerbBits(left), expected) <
                   PredictiveGrammar::agreementGroup(wordList->getVerbBits(right), expected);
        });
    }

    QStringList results;
    QSet<QString> seen;
    for (int index : pool)
    {
        const QString word = wordList->getWord(index);
        QString rest = word.mid(stem.size());
        if (!stem.isEmpty() && rest.size() < m_minimumCompletion)
        {
            continue;
        }

        // Acronyms and mixed case ("ANTAI", "McDonald"): only when the typed part
        // has already the case of the dictionary (the first letter aside)
        const QString tail = word.mid(1);
        if (!isUpper && tail != tail.toLower())
        {
            const QString typedTail = stem.size() > 1 ? stem.mid(1) : QString();
            const QString wordTail = stem.size() > 1 ? word.mid(1, stem.size() - 1) : QString();
            if (wordTail != typedTail)
            {
                continue;
            }
        }

        if (isUpper)
        {
            rest = rest.toUpper();
        }
        rest.replace(QLatin1Char('\''), apostrophe);
        rest.replace(TYPOGRAPHIC_APOSTROPHE, apostrophe);

        const QString full = head + stem + rest;
        const QString key = PredictiveWordList::getLookupKey(full);
        if (!seen.contains(key))
        {
            seen.insert(key);
            results << full;
            if (results.size() >= m_maximumSuggestions)
            {
                break;
            }
        }
    }
    return results;
}

}   // namespace pdfplugin
