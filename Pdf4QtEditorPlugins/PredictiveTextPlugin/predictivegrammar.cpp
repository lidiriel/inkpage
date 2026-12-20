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

#include "predictivegrammar.h"

#include <QRegularExpression>
#include <QSet>

#include <optional>

namespace pdfplugin
{

const QStringList& PredictiveGrammar::getElisions()
{
    static const QStringList elisions = { "l'", "d'", "qu'", "j'", "m'", "t'", "s'", "n'", "c'", "jusqu'", "lorsqu'", "puisqu'", "quoiqu'" };
    return elisions;
}

int PredictiveGrammar::getElisionBit(const QString& head)
{
    const qsizetype index = getElisions().indexOf(getElisionKey(head));
    return index >= 0 ? (1 << index) : 0;
}

QString PredictiveGrammar::getElisionKey(const QString& head)
{
    return head.toLower().replace(QChar(0x2019), QLatin1Char('\''));
}

bool PredictiveGrammar::canElide(const QString& word)
{
    static const QString vowelsAndH = QStringLiteral("aàâäeéèêëiîïoôöuùûüyÿhœæ");
    return !word.isEmpty() && vowelsAndH.contains(word.front().toLower());
}

QStringList PredictiveGrammar::splitElisions(const QStringList& words)
{
    static const QRegularExpression elided(QStringLiteral("^(jusqu|lorsqu|puisqu|quoiqu|qu|[cdjlmnst])'(.+)$"));

    QStringList result;
    for (const QString& word : words)
    {
        const QString normalized = getElisionKey(word);
        const QRegularExpressionMatch match = elided.match(normalized);
        if (match.hasMatch())
        {
            result << match.captured(1) + QLatin1Char('\'') << match.captured(2);
        }
        else
        {
            result << normalized;
        }
    }
    return result;
}

PredictiveGrammar::Expectation PredictiveGrammar::expectation(const QStringList& context)
{
    static const QHash<QString, int> subjects = {
        { "je", P1SG }, { "j'", P1SG }, { "tu", P2SG }, { "il", P3SG }, { "elle", P3SG }, { "on", P3SG },
        { "nous", P1PL }, { "vous", P2PL }, { "ils", P3PL }, { "elles", P3PL }
    };

    // Words which may stand between the subject and the verb
    static const QSet<QString> clitics = { "ne", "n'", "me", "m'", "te", "t'", "se", "s'", "le", "la", "les", "l'", "lui", "leur", "y", "en", "nous", "vous" };

    // Negation words, which may stand between an auxiliary or a modal verb and the verb
    static const QSet<QString> adverbs = { "pas", "plus", "jamais", "rien", "point", "guère", "déjà", "bien", "tout" };

    // Forms of avoir and être (compound tenses): a past participle follows
    static const QSet<QString> auxiliaries = {
        // avoir
        "ai", "as", "a", "avons", "avez", "ont",
        "avais", "avait", "avions", "aviez", "avaient",
        "aurai", "auras", "aura", "aurons", "aurez", "auront",
        "aurais", "aurait", "aurions", "auriez", "auraient",
        "aie", "aies", "ait", "ayons", "ayez", "aient", "eu", "avoir", "ayant",
        // être
        "suis", "es", "est", "sommes", "êtes", "sont",
        "étais", "était", "étions", "étiez", "étaient",
        "serai", "seras", "sera", "serons", "serez", "seront",
        "serais", "serait", "serions", "seriez", "seraient",
        "sois", "soit", "soyons", "soyez", "soient", "été", "être", "étant"
    };

    // Words usually followed by an infinitive
    static const QSet<QString> infinitiveTriggers = {
        // prepositions
        "pour", "sans", "afin", "avant",
        // aller, vouloir, pouvoir, devoir, savoir, falloir, laisser, faire, aimer, préférer
        "vais", "vas", "va", "allons", "allez", "vont", "aller", "allait", "allais",
        "veux", "veut", "voulons", "voulez", "veulent", "voulais", "voulait", "voudrais",
        "voudrait", "voudrions", "voudriez", "voudraient",
        "peux", "peut", "pouvons", "pouvez", "peuvent", "pouvais", "pouvait",
        "pourrais", "pourrait", "pourrions", "pourriez", "pourraient",
        "dois", "doit", "devons", "devez", "doivent", "devais", "devait", "devrais",
        "devrait", "devrions", "devriez", "devraient",
        "sais", "sait", "savons", "savez", "savent",
        "faut", "fallait", "faudra", "faudrait",
        "laisse", "laisser", "fais", "fait", "faire",
        "aime", "aimes", "aimons", "aimez", "aiment", "aimerais", "aimerait",
        "préfère", "préfères", "préférons", "préférez", "préfèrent"
    };

    const QStringList words = splitElisions(context);
    qsizetype i = words.size() - 1;

    // Negation and adverbs right before the verb are skipped ("je n'ai pas mang")
    while (i >= 0 && adverbs.contains(words[i]))
    {
        --i;
    }

    if (i >= 0 && auxiliaries.contains(words[i]))
    {
        return { PastParticiple, QStringLiteral("auxiliary ") + words[i] };
    }

    if (i >= 0 && infinitiveTriggers.contains(words[i]))
    {
        return { Infinitive, QStringLiteral("before an infinitive: ") + words[i] };
    }

    // Subject pronoun, possibly followed by object pronouns or ne
    std::optional<int> subject;
    while (i >= 0)
    {
        const QString& word = words[i];
        if (word == QLatin1String("nous") || word == QLatin1String("vous"))
        {
            // Subject ("nous mangeons") or object ("je vous parle"): another
            // subject is searched before it
            subject = subjects.value(word);
            --i;
            continue;
        }

        if (subjects.contains(word))
        {
            return { subjects.value(word), QStringLiteral("subject ") + word };
        }

        if (clitics.contains(word))
        {
            --i;
            continue;
        }

        break;
    }

    if (subject.has_value())
    {
        return { *subject, QStringLiteral("subject nous/vous") };
    }

    return Expectation();
}

int PredictiveGrammar::agreementGroup(int verbBits, const Expectation& expected)
{
    if (!expected.bits)
    {
        return 1;
    }

    if (verbBits & expected.bits)
    {
        return 0;
    }

    if ((expected.bits & Persons) && (verbBits & Persons))
    {
        // A conjugated form for another person
        return 2;
    }

    if ((expected.bits & (PastParticiple | Infinitive)) && (verbBits & (Persons | PresentParticiple)))
    {
        // A conjugated form, where a participle or an infinitive is expected
        return 2;
    }

    return 1;
}

}   // namespace pdfplugin
