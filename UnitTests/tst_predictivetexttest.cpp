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

// Tests of the engine of the Predictive Text plugin, ported from the tests of
// Predictive Writer (test_wordlist.py, test_grammar.py, test_engine.py,
// test_keymap.py, test_french_real.py).

#include "predictiveengine.h"
#include "predictivegrammar.h"
#include "predictivekeymap.h"
#include "predictivewordlist.h"

#include <QElapsedTimer>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

using pdfplugin::PredictiveEngine;
using pdfplugin::PredictiveGrammar;
using pdfplugin::PredictiveKeyMap;
using pdfplugin::PredictiveWordList;

using Entries = std::vector<PredictiveWordList::Entry>;

class PredictiveTextTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();

    // Word list
    void wordListRankingByFrequencyThenLength();
    void wordListExactWordIsNotSuggested();
    void wordListCaseInsensitiveAndMergedSpellings();
    void wordListTypographicApostrophe();
    void wordListNoMatchAndEmptyPrefix();
    void wordListLoadFile();
    void wordListUnsortedFile();
    void wordListCandidatesWithElisionBit();
    void wordListElisionPairsRankFirst();

    // Grammar
    void grammarExpectation_data();
    void grammarExpectation();
    void grammarAgreementGroups();
    void grammarHelpers();

    // Engine
    void engineBasicAndCapitalisation();
    void engineAcronymNeedsMatchingCase();
    void engineOneLetterCompletionsAreSkipped();
    void engineMinimumPrefix();
    void engineElision();
    void engineApostropheStyle();
    void engineHyphen();
    void engineWithoutWordList();
    void engineLoadWordList();
    void engineFrequencyOrderWithoutContext();
    void engineConjugation_data();
    void engineConjugation();
    void engineConflictingFormsGoLast();
    void engineElisionSuggestsAtOnceAndFilters();
    void engineCompletes();
    void engineOneLetterForms();
    void engineExtractContext_data();
    void engineExtractContext();
    void engineExtractContextLimits();

    // Keys
    void keysAccept();
    void keysEscapeAndBackspace();
    void keysArrowsOnlyWhenListShown();
    void keysAltDigitPicks();
    void keysTypingAndModifiers();
    void keysPage();
    void keysAcceptSettings();

    // Real French and English word lists
    void frenchFirstSuggestion_data();
    void frenchFirstSuggestion();
    void frenchRareProperNounsNotFirst();
    void frenchElisionNeverOffersForbiddenForms();
    void frenchObjectPronounThenVerb();
    void englishWordList();

private:
    static PredictiveEngine createSmallEngine();
    static PredictiveEngine createFrenchGrammarEngine();
    static QStringList words(const PredictiveWordList& wordList, const std::vector<int>& indices);
    static bool writeFile(const QString& path, const QByteArray& data);

    std::shared_ptr<const PredictiveWordList> m_french;
    std::shared_ptr<const PredictiveWordList> m_english;
};

static const QString FR = QStringLiteral("fr_FR");
static const QString EN = QStringLiteral("en_US");

void PredictiveTextTest::initTestCase()
{
    QElapsedTimer timer;
    timer.start();
    QString errorMessage;
    m_french = PredictiveEngine::loadWordList(QStringLiteral(PREDICTIVE_TEXT_DATA_DIR), FR, &errorMessage);
    QVERIFY2(m_french, qPrintable(errorMessage));
    qInfo("French word list: %d words, loaded in %lld ms", m_french->size(), timer.elapsed());

    timer.restart();
    m_english = PredictiveEngine::loadWordList(QStringLiteral(PREDICTIVE_TEXT_DATA_DIR), EN, &errorMessage);
    QVERIFY2(m_english, qPrintable(errorMessage));
    qInfo("English word list: %d words, loaded in %lld ms", m_english->size(), timer.elapsed());
}

PredictiveEngine PredictiveTextTest::createSmallEngine()
{
    PredictiveEngine engine;
    engine.setMinimumPrefix(3);
    engine.setMaximumSuggestions(3);
    engine.setWordList(FR, std::make_shared<PredictiveWordList>(PredictiveWordList::fromEntries({
        { "prédiction", 9 }, { "prédire", 5 }, { "arbre", 3 }, { "arbres", 1 }, { "aujourd'hui", 4 },
        { "peut-être", 2 }, { "Allemagne", 1 }, { "pré", 9 }, { "ANTAI", 9 }, { "antenne", 1 } })));
    engine.setWordList(EN, std::make_shared<PredictiveWordList>(PredictiveWordList::fromEntries({ { "hello", 1 } })));
    return engine;
}

PredictiveEngine PredictiveTextTest::createFrenchGrammarEngine()
{
    // Small word list with grammar bits, as build_wordlist.py generates them
    using G = PredictiveGrammar;
    const int l = G::getElisionBit("l'");
    const int d = G::getElisionBit("d'");
    const int j = G::getElisionBit("j'");
    const int n = G::getElisionBit("n'");

    PredictiveEngine engine;
    engine.setMinimumPrefix(3);
    engine.setMaximumSuggestions(5);
    engine.setMinimumCompletion(2);
    engine.setWordList(FR, std::make_shared<PredictiveWordList>(PredictiveWordList::fromEntries({
        // word, frequency, verb bits, elision bits
        { "mange", 900, G::P1SG | G::P3SG, 0 },
        { "manger", 800, G::Infinitive, 0 },
        { "mangé", 700, G::PastParticiple, 0 },
        { "mangent", 600, G::P3PL, 0 },
        { "mangez", 500, G::P2PL, 0 },
        { "mangeons", 100, G::P1PL, 0 },
        { "mangeoire", 50, 0, 0 },
        { "ai", 1000, G::P1SG, j | n },
        { "aime", 900, G::P1SG | G::P3SG, j | n | l },
        { "avais", 800, G::P1SG | G::P2SG, j | n },
        { "arbre", 700, 0, l | d },
        { "arbres", 690, 0, d },
        { "année", 680, 0, l | d },
        { "aimons", 300, G::P1PL, n | l },
        { "chat", 950, 0, 0 } })));
    return engine;
}

QStringList PredictiveTextTest::words(const PredictiveWordList& wordList, const std::vector<int>& indices)
{
    QStringList result;
    for (int index : indices)
    {
        result << wordList.getWord(index);
    }
    return result;
}

bool PredictiveTextTest::writeFile(const QString& path, const QByteArray& data)
{
    QFile file(path);
    return file.open(QFile::WriteOnly) && file.write(data) == data.size();
}

// Word list ---------------------------------------------------------------------

void PredictiveTextTest::wordListRankingByFrequencyThenLength()
{
    const PredictiveWordList wordList = PredictiveWordList::fromEntries({ { "prédiction", 50 }, { "prédire", 80 }, { "prédicat", 0 }, { "prédit", 0 }, { "autre", 99 } });
    QCOMPARE(wordList.complete("prédi", 5), QStringList({ "prédire", "prédiction", "prédit", "prédicat" }));
    QCOMPARE(wordList.complete("prédi", 2), QStringList({ "prédire", "prédiction" }));
}

void PredictiveTextTest::wordListExactWordIsNotSuggested()
{
    const PredictiveWordList wordList = PredictiveWordList::fromEntries({ { "pré", 100 }, { "présent", 1 } });
    QCOMPARE(wordList.complete("pré"), QStringList({ "présent" }));
}

void PredictiveTextTest::wordListCaseInsensitiveAndMergedSpellings()
{
    const PredictiveWordList wordList = PredictiveWordList::fromEntries({ { "Paris", 10 }, { "paris", 3 }, { "parisien", 1 } });
    QCOMPARE(wordList.complete("par"), QStringList({ "Paris", "parisien" }));
    QCOMPARE(wordList.complete("PAR"), QStringList({ "Paris", "parisien" }));
    QVERIFY(wordList.indexOf("PARIS") >= 0);
}

void PredictiveTextTest::wordListTypographicApostrophe()
{
    const PredictiveWordList wordList = PredictiveWordList::fromEntries({ { "aujourd'hui", 5 } });
    QCOMPARE(wordList.complete(QStringLiteral("aujourd’")), QStringList({ "aujourd'hui" }));
}

void PredictiveTextTest::wordListNoMatchAndEmptyPrefix()
{
    const PredictiveWordList wordList = PredictiveWordList::fromEntries({ { "chat", 1 } });
    QCOMPARE(wordList.complete("chien"), QStringList());
    QCOMPARE(wordList.complete(""), QStringList());
    QCOMPARE(wordList.complete("zzz"), QStringList());
}

void PredictiveTextTest::wordListLoadFile()
{
    QTemporaryDir directory;
    const QString path = directory.filePath("x.words.tsv");
    QVERIFY(writeFile(path, QStringLiteral("maison\t3\nmaisons\t1\nmaître\t2\n").toUtf8()));

    PredictiveWordList wordList;
    QVERIFY(wordList.load(path));
    QCOMPARE(wordList.size(), 3);
    QCOMPARE(wordList.complete("mai"), QStringList({ "maison", "maisons" })); // "î" is not "i"
    QCOMPARE(wordList.complete("maî"), QStringList({ "maître" }));
    QCOMPARE(wordList.getFrequency(wordList.indexOf("maître")), 2);

    PredictiveWordList missing;
    QString errorMessage;
    QVERIFY(!missing.load(directory.filePath("missing.tsv"), &errorMessage));
    QVERIFY(!errorMessage.isEmpty());
}

void PredictiveTextTest::wordListUnsortedFile()
{
    // Two columns, three columns, an unsorted file with a duplicate key, CRLF
    QTemporaryDir directory;
    const QString path = directory.filePath("x.words.tsv");
    QVERIFY(writeFile(path, QByteArray("chien\t5\t1\t0\r\nchat\t3\r\nChat\t9\r\n")));

    PredictiveWordList wordList;
    QVERIFY(wordList.load(path));
    QCOMPARE(wordList.size(), 2);
    QCOMPARE(wordList.complete("ch"), QStringList({ "Chat", "chien" }));
    QCOMPARE(wordList.getVerbBits(wordList.indexOf("chien")), 1);
}

void PredictiveTextTest::wordListCandidatesWithElisionBit()
{
    const PredictiveWordList wordList = PredictiveWordList::fromEntries({ { "arbre", 5, 0, 1 }, { "arbres", 9, 0, 2 }, { "ami", 3, 0, 1 }, { "chat", 99, 0, 0 } });
    QCOMPARE(words(wordList, wordList.candidates("", 10, 1)), QStringList({ "arbre", "ami" }));
    QCOMPARE(words(wordList, wordList.candidates("ar", 10, 1)), QStringList({ "arbre" }));
    QCOMPARE(words(wordList, wordList.candidates("ar", 10)), QStringList({ "arbres", "arbre" }));
    QVERIFY(wordList.hasGrammar());
}

void PredictiveTextTest::wordListElisionPairsRankFirst()
{
    PredictiveWordList wordList = PredictiveWordList::fromEntries({ { "est", 900, 0, 1 }, { "année", 100, 0, 1 }, { "arbre", 50, 0, 1 }, { "un", 80, 0, 1 } });

    QTemporaryDir directory;
    const QString path = directory.filePath("x.elisions.tsv");
    QVERIFY(writeFile(path, QStringLiteral("l'\tannée\t70\nl'\tun\t60\nl'\tinconnu\t9\n").toUtf8()));

    const int bit = PredictiveGrammar::getElisionBit("l'");
    QCOMPARE(wordList.loadElisionPairs(path), 2); // the unknown word is ignored
    wordList.prepareElisions();
    QCOMPARE(words(wordList, wordList.candidates("", 10, bit)), QStringList({ "année", "un", "est", "arbre" })); // pairs first, then frequency
    QCOMPARE(words(wordList, wordList.candidates("a", 10, bit)), QStringList({ "année", "arbre" }));
}

// Grammar -----------------------------------------------------------------------

void PredictiveTextTest::grammarExpectation_data()
{
    using G = PredictiveGrammar;
    QTest::addColumn<QStringList>("context");
    QTest::addColumn<int>("bits");

    QTest::newRow("je") << QStringList({ "je" }) << int(G::P1SG);
    QTest::newRow("j'") << QStringList({ "j'" }) << int(G::P1SG);
    QTest::newRow("tu") << QStringList({ "tu" }) << int(G::P2SG);
    QTest::newRow("elle") << QStringList({ "elle" }) << int(G::P3SG);
    QTest::newRow("on") << QStringList({ "on" }) << int(G::P3SG);
    QTest::newRow("nous") << QStringList({ "nous" }) << int(G::P1PL);
    QTest::newRow("vous") << QStringList({ "vous" }) << int(G::P2PL);
    QTest::newRow("ils") << QStringList({ "ils" }) << int(G::P3PL);
    QTest::newRow("je ne le") << QStringList({ "je", "ne", "le" }) << int(G::P1SG); // object pronoun and negation skipped
    QTest::newRow("je vous") << QStringList({ "je", "vous" }) << int(G::P1SG); // "vous" is the object here
    QTest::newRow("nous nous") << QStringList({ "nous", "nous" }) << int(G::P1PL);
    QTest::newRow("qu'il") << QStringList({ "qu'il" }) << int(G::P3SG); // elided word split
    QTest::newRow("s’ils") << QStringList({ QStringLiteral("s’ils") }) << int(G::P3PL); // typographic apostrophe
    QTest::newRow("j'ai") << QStringList({ "j'ai" }) << int(G::PastParticiple);
    QTest::newRow("je n'ai pas") << QStringList({ "je", "n'ai", "pas" }) << int(G::PastParticiple);
    QTest::newRow("elle est") << QStringList({ "elle", "est" }) << int(G::PastParticiple);
    QTest::newRow("il a bien") << QStringList({ "il", "a", "bien" }) << int(G::PastParticiple);
    QTest::newRow("il faut") << QStringList({ "il", "faut" }) << int(G::Infinitive);
    QTest::newRow("je vais") << QStringList({ "je", "vais" }) << int(G::Infinitive);
    QTest::newRow("pour") << QStringList({ "pour" }) << int(G::Infinitive);
    QTest::newRow("le chat") << QStringList({ "le", "chat" }) << 0; // noun subjects: not handled
    QTest::newRow("empty") << QStringList() << 0;
}

void PredictiveTextTest::grammarExpectation()
{
    QFETCH(QStringList, context);
    QFETCH(int, bits);
    QCOMPARE(PredictiveGrammar::expectation(context).bits, bits);
}

void PredictiveTextTest::grammarAgreementGroups()
{
    using G = PredictiveGrammar;
    const G::Expectation nous = G::expectation({ "nous" });
    QCOMPARE(G::agreementGroup(G::P1PL, nous), 0); // mangeons
    QCOMPARE(G::agreementGroup(G::P1SG | G::P3SG, nous), 2); // mange
    QCOMPARE(G::agreementGroup(G::Infinitive, nous), 1); // manger: neutral
    QCOMPARE(G::agreementGroup(0, nous), 1); // a noun
    const G::Expectation pastParticiple = G::expectation({ "j'ai" });
    QCOMPARE(G::agreementGroup(G::PastParticiple, pastParticiple), 0); // mangé
    QCOMPARE(G::agreementGroup(G::P1SG, pastParticiple), 2); // mange
    QCOMPARE(G::agreementGroup(G::Infinitive, pastParticiple), 1);
    QCOMPARE(G::agreementGroup(G::P1SG, G::Expectation()), 1);
}

void PredictiveTextTest::grammarHelpers()
{
    QVERIFY(PredictiveGrammar::canElide("arbre"));
    QVERIFY(PredictiveGrammar::canElide("Hôtel"));
    QVERIFY(!PredictiveGrammar::canElide("chat"));
    QCOMPARE(PredictiveGrammar::getElisionKey(QStringLiteral("L’")), QString("l'"));
    QCOMPARE(PredictiveGrammar::splitElisions({ "J'ai", "mangé" }), QStringList({ "j'", "ai", "mangé" }));
    QCOMPARE(PredictiveGrammar::getElisionBit("l'"), 1);
    QCOMPARE(PredictiveGrammar::getElisionBit("QU'"), 4);
    QCOMPARE(PredictiveGrammar::getElisionBit("le"), 0);
}

// Engine ------------------------------------------------------------------------

void PredictiveTextTest::engineBasicAndCapitalisation()
{
    const PredictiveEngine engine = createSmallEngine();
    QCOMPARE(engine.suggest("prédi", {}, FR), QStringList({ "prédiction", "prédire" }));
    QCOMPARE(engine.suggest("Prédi", {}, FR), QStringList({ "Prédiction", "Prédire" }));
    QCOMPARE(engine.suggest("PRÉDI", {}, FR), QStringList({ "PRÉDICTION", "PRÉDIRE" }));
    QCOMPARE(engine.suggest("allem", {}, FR), QStringList({ "allemagne" }));
}

void PredictiveTextTest::engineAcronymNeedsMatchingCase()
{
    const PredictiveEngine engine = createSmallEngine();
    QCOMPARE(engine.suggest("ant", {}, FR), QStringList({ "antenne" }));
    QCOMPARE(engine.suggest("ANT", {}, FR), QStringList({ "ANTAI", "ANTENNE" }));
}

void PredictiveTextTest::engineOneLetterCompletionsAreSkipped()
{
    PredictiveEngine engine;
    engine.setMinimumCompletion(2);
    engine.setWordList(FR, std::make_shared<PredictiveWordList>(PredictiveWordList::fromEntries({ { "chats", 9 }, { "chateau", 1 } })));
    QCOMPARE(engine.suggest("chat", {}, FR), QStringList({ "chateau" }));
}

void PredictiveTextTest::engineMinimumPrefix()
{
    const PredictiveEngine engine = createSmallEngine();
    QCOMPARE(engine.suggest("pr", {}, FR), QStringList());
}

void PredictiveTextTest::engineElision()
{
    const PredictiveEngine engine = createSmallEngine();
    QCOMPARE(engine.suggest("l'arb", {}, FR), QStringList({ "l'arbre", "l'arbres" }));
    QCOMPARE(engine.suggest(QStringLiteral("L’arb"), {}, FR).value(0), QStringLiteral("L’arbre"));
    QCOMPARE(engine.suggest("qu'ar", {}, FR), QStringList()); // the stem "ar" is too short
    QCOMPARE(engine.suggest("l'arb", {}, EN), QStringList()); // no elided words in English
}

void PredictiveTextTest::engineApostropheStyle()
{
    const PredictiveEngine engine = createSmallEngine();
    QCOMPARE(engine.suggest("aujou", {}, FR), QStringList({ "aujourd'hui" }));
    QCOMPARE(engine.suggest("aujou", {}, FR, QChar(0x2019)), QStringList({ QStringLiteral("aujourd’hui") }));
    QCOMPARE(engine.suggest(QStringLiteral("aujourd’h"), {}, FR), QStringList({ QStringLiteral("aujourd’hui") }));
}

void PredictiveTextTest::engineHyphen()
{
    const PredictiveEngine engine = createSmallEngine();
    QCOMPARE(engine.suggest("peut-", {}, FR), QStringList({ "peut-être" }));
}

void PredictiveTextTest::engineWithoutWordList()
{
    const PredictiveEngine engine;
    QVERIFY(!engine.isLoaded(FR));
    QCOMPARE(engine.suggest("bonjour", {}, FR), QStringList());
}

void PredictiveTextTest::engineLoadWordList()
{
    QTemporaryDir directory;
    QVERIFY(writeFile(directory.filePath("xx_XX.words.tsv"), QByteArray("bonjour\t1\n")));

    PredictiveEngine engine;
    engine.setWordList("xx_XX", PredictiveEngine::loadWordList(directory.path(), "xx_XX"));
    QVERIFY(engine.isLoaded("xx_XX"));
    QCOMPARE(engine.suggest("bon", {}, "xx_XX"), QStringList({ "bonjour" }));

    QString errorMessage;
    QVERIFY(!PredictiveEngine::loadWordList(directory.path(), "zz_ZZ", &errorMessage));
    QVERIFY(!errorMessage.isEmpty());
}

void PredictiveTextTest::engineFrequencyOrderWithoutContext()
{
    const PredictiveEngine engine = createFrenchGrammarEngine();
    QCOMPARE(engine.suggest("man", {}, FR).mid(0, 3), QStringList({ "mange", "manger", "mangé" }));
}

void PredictiveTextTest::engineConjugation_data()
{
    QTest::addColumn<QStringList>("context");
    QTest::addColumn<QString>("first");

    QTest::newRow("nous") << QStringList({ "nous" }) << "mangeons";
    QTest::newRow("vous") << QStringList({ "vous" }) << "mangez";
    QTest::newRow("ils") << QStringList({ "ils" }) << "mangent";
    QTest::newRow("je") << QStringList({ "je" }) << "mange";
    QTest::newRow("j'ai") << QStringList({ "j'ai" }) << "mangé";
    QTest::newRow("il faut") << QStringList({ "il", "faut" }) << "manger";
    QTest::newRow("je vais") << QStringList({ "je", "vais" }) << "manger";
}

void PredictiveTextTest::engineConjugation()
{
    QFETCH(QStringList, context);
    QFETCH(QString, first);
    const PredictiveEngine engine = createFrenchGrammarEngine();
    QCOMPARE(engine.suggest("man", context, FR).value(0), first);
}

void PredictiveTextTest::engineConflictingFormsGoLast()
{
    const PredictiveEngine engine = createFrenchGrammarEngine();
    const QStringList suggestions = engine.suggest("man", { "nous" }, FR);
    QCOMPARE(suggestions.value(0), QString("mangeons"));
    QVERIFY(suggestions.indexOf("manger") >= 0);
    QVERIFY(suggestions.indexOf("manger") < suggestions.indexOf("mange")); // neutral before conflicting
}

void PredictiveTextTest::engineElisionSuggestsAtOnceAndFilters()
{
    const PredictiveEngine engine = createFrenchGrammarEngine();
    QCOMPARE(engine.suggest("j'", {}, FR).mid(0, 3), QStringList({ "j'ai", "j'aime", "j'avais" }));
    // Capital letter and typographic apostrophe kept; "J’ai" would add only one letter
    QCOMPARE(engine.suggest(QStringLiteral("J’a"), {}, FR).mid(0, 2), QStringList({ QStringLiteral("J’aime"), QStringLiteral("J’avais") }));
    const QStringList suggestions = engine.suggest("l'", {}, FR);
    QCOMPARE(suggestions.mid(0, 3), QStringList({ "l'aime", "l'arbre", "l'année" }));
    QVERIFY(!suggestions.contains("l'arbres"));
    QVERIFY(!suggestions.contains("l'chat"));
    QCOMPARE(engine.suggest("d'arb", {}, FR), QStringList({ "d'arbre", "d'arbres" }));
}

void PredictiveTextTest::engineCompletes()
{
    const PredictiveEngine engine = createFrenchGrammarEngine();
    QVERIFY(engine.completes("man", FR));
    QVERIFY(!engine.completes("ma", FR));
    QVERIFY(engine.completes("j'", FR));
    QVERIFY(engine.completes("l'a", FR));
}

void PredictiveTextTest::engineOneLetterForms()
{
    QCOMPARE(PredictiveEngine().getMinimumCompletion(), 1);
    PredictiveEngine engine = createFrenchGrammarEngine();
    engine.setMinimumCompletion(1);
    QCOMPARE(engine.suggest("mang", { "je" }, FR).value(0), QString("mange"));
    QCOMPARE(engine.suggest("mang", { "j'ai" }, FR).value(0), QString("mangé"));
}

void PredictiveTextTest::engineExtractContext_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("prefix");
    QTest::addColumn<QStringList>("context");

    QTest::newRow("empty") << "" << "" << QStringList();
    QTest::newRow("prédi") << "prédi" << "prédi" << QStringList();
    QTest::newRow("La prédi") << "La prédi" << "prédi" << QStringList({ "La" });
    QTest::newRow("five words") << "un deux trois quatre cinq" << "cinq" << QStringList({ "deux", "trois", "quatre" });
    QTest::newRow("space") << "hello " << "" << QStringList({ "hello" });
    QTest::newRow("comma") << "Bonjour, mon" << "mon" << QStringList({ "Bonjour" });
    QTest::newRow("l'") << "c'est l'" << "l'" << QStringList({ "c'est" });
    QTest::newRow("l’arb") << QStringLiteral("c\u2019est l\u2019arb") << QStringLiteral("l\u2019arb") << QStringList({ QStringLiteral("c\u2019est") });
    QTest::newRow("aujourd'hui") << "aujourd'hui" << "aujourd'hui" << QStringList();
    QTest::newRow("peut-être") << "peut-être" << "peut-être" << QStringList();
    QTest::newRow("peut-") << "peut-" << "peut-" << QStringList();
    QTest::newRow("sentence") << "fin. Début" << "Début" << QStringList({ "fin" });
    QTest::newRow("snake_case") << "snake_case" << "case" << QStringList({ "snake" });
    QTest::newRow("paren") << "(paren" << "paren" << QStringList();
    QTest::newRow("hyphen alone") << "x -" << "" << QStringList({ "x" });
    QTest::newRow("new line") << "je\nmang" << "mang" << QStringList({ "je" });
}

void PredictiveTextTest::engineExtractContext()
{
    QFETCH(QString, text);
    QFETCH(QString, prefix);
    QFETCH(QStringList, context);
    const auto [actualPrefix, actualContext] = PredictiveEngine::extractContext(text);
    QCOMPARE(actualPrefix, prefix);
    QCOMPARE(actualContext, context);
}

void PredictiveTextTest::engineExtractContextLimits()
{
    QCOMPARE(PredictiveEngine::extractContext("a b c d", 1), std::make_pair(QString("d"), QStringList({ "c" })));
    QCOMPARE(PredictiveEngine::extractContext("a b c d", 0), std::make_pair(QString("d"), QStringList()));

    // A long paragraph: only its end is read
    const QString text = QString("mot ").repeated(1000) + "fin";
    QCOMPARE(PredictiveEngine::extractContext(text), std::make_pair(QString("fin"), QStringList({ "mot", "mot", "mot" })));

    QVERIFY(PredictiveEngine::isWordCharacter(QChar(0x00E9)));
    QVERIFY(PredictiveEngine::isWordCharacter(QChar(0x2019)));
    QVERIFY(PredictiveEngine::isWordCharacter('-'));
    QVERIFY(PredictiveEngine::isWordCharacter('7'));
    QVERIFY(!PredictiveEngine::isWordCharacter(' '));
    QVERIFY(!PredictiveEngine::isWordCharacter('.'));
}

// Keys --------------------------------------------------------------------------

static PredictiveKeyMap::KeyAction act(int key, Qt::KeyboardModifiers modifiers = Qt::NoModifier, const QString& text = QString(),
                                       int words = 6, bool shown = true, PredictiveKeyMap::AcceptKeys accept = PredictiveKeyMap::AcceptKeys::TabOrEnter)
{
    return PredictiveKeyMap::actionForKey(key, modifiers, text, words, qMin(words, 6), shown, accept);
}

using Action = PredictiveKeyMap::Action;
using KeyAction = PredictiveKeyMap::KeyAction;

void PredictiveTextTest::keysAccept()
{
    QCOMPARE(act(Qt::Key_Tab), KeyAction({ Action::Accept, true }));
    QCOMPARE(act(Qt::Key_Return), KeyAction({ Action::Accept, true }));
    QCOMPARE(act(Qt::Key_Enter, Qt::KeypadModifier), KeyAction({ Action::Accept, true }));
    // Shift+Enter, Ctrl+Tab... are not accept keys
    QCOMPARE(act(Qt::Key_Return, Qt::ShiftModifier).action, Action::Close);
    QCOMPARE(act(Qt::Key_Tab, Qt::ControlModifier), KeyAction({ Action::Close, false }));
}

void PredictiveTextTest::keysEscapeAndBackspace()
{
    QCOMPARE(act(Qt::Key_Escape), KeyAction({ Action::Close, true }));
    // Backspace must still delete a character
    QCOMPARE(act(Qt::Key_Backspace), KeyAction({ Action::Close, false }));
}

void PredictiveTextTest::keysArrowsOnlyWhenListShown()
{
    QCOMPARE(act(Qt::Key_Down), KeyAction({ Action::Move, true, -1, 1 }));
    QCOMPARE(act(Qt::Key_Up), KeyAction({ Action::Move, true, -1, -1 }));
    QCOMPARE(act(Qt::Key_Down, Qt::NoModifier, QString(), 6, false), KeyAction({ Action::Close, false }));
    QCOMPARE(act(Qt::Key_Down, Qt::NoModifier, QString(), 1), KeyAction({ Action::Close, false }));
}

void PredictiveTextTest::keysAltDigitPicks()
{
    for (int digit = 1; digit <= 6; ++digit)
    {
        QCOMPARE(act(Qt::Key_1 + digit - 1, Qt::AltModifier), KeyAction({ Action::Pick, true, digit - 1 }));
    }
    QCOMPARE(act(Qt::Key_7, Qt::AltModifier).action, Action::Close); // Alt+7, 6 words
    QCOMPARE(act(Qt::Key_1, Qt::AltModifier, QString(), 6, false).action, Action::Close);
    QCOMPARE(act(Qt::Key_1, Qt::AltModifier | Qt::ShiftModifier).action, Action::Close);

    // 30 words, 6 visible: Alt+6 picks, Alt+7 does not
    QCOMPARE(PredictiveKeyMap::actionForKey(Qt::Key_6, Qt::AltModifier, QString(), 30, 6, true, PredictiveKeyMap::AcceptKeys::Enter), KeyAction({ Action::Pick, true, 5 }));
    QCOMPARE(PredictiveKeyMap::actionForKey(Qt::Key_7, Qt::AltModifier, QString(), 30, 6, true, PredictiveKeyMap::AcceptKeys::Enter).action, Action::Close);
}

void PredictiveTextTest::keysTypingAndModifiers()
{
    QCOMPARE(act(Qt::Key_A, Qt::NoModifier, "a"), KeyAction({ Action::Close, false }));
    QCOMPARE(act(Qt::Key_Shift, Qt::ShiftModifier), KeyAction({ Action::Keep, false }));
    QCOMPARE(act(Qt::Key_AltGr), KeyAction({ Action::Keep, false }));
    QCOMPARE(act(Qt::Key_Dead_Circumflex), KeyAction({ Action::Keep, false }));
}

void PredictiveTextTest::keysPage()
{
    QCOMPARE(act(Qt::Key_PageDown), KeyAction({ Action::Page, true, -1, 1 }));
    QCOMPARE(act(Qt::Key_PageUp), KeyAction({ Action::Page, true, -1, -1 }));
    QCOMPARE(act(Qt::Key_PageDown, Qt::NoModifier, QString(), 6, false), KeyAction({ Action::Close, false }));
}

void PredictiveTextTest::keysAcceptSettings()
{
    using AcceptKeys = PredictiveKeyMap::AcceptKeys;

    // Enter only (the default): Tab closes the list and reaches the editor
    QCOMPARE(act(Qt::Key_Return, Qt::NoModifier, QString(), 6, true, AcceptKeys::Enter).action, Action::Accept);
    QCOMPARE(act(Qt::Key_Tab, Qt::NoModifier, QString(), 6, true, AcceptKeys::Enter), KeyAction({ Action::Close, false }));

    // Tab only: Enter closes the list and reaches the editor
    QCOMPARE(act(Qt::Key_Tab, Qt::NoModifier, QString(), 6, true, AcceptKeys::Tab).action, Action::Accept);
    QCOMPARE(act(Qt::Key_Return, Qt::NoModifier, QString(), 6, true, AcceptKeys::Tab), KeyAction({ Action::Close, false }));

    QCOMPARE(PredictiveKeyMap::getAcceptKeys("tab"), AcceptKeys::Tab);
    QCOMPARE(PredictiveKeyMap::getAcceptKeys("tab_enter"), AcceptKeys::TabOrEnter);
    QCOMPARE(PredictiveKeyMap::getAcceptKeys("enter"), AcceptKeys::Enter);
    QCOMPARE(PredictiveKeyMap::getAcceptKeys("bogus"), AcceptKeys::Enter);
    for (AcceptKeys keys : { AcceptKeys::Enter, AcceptKeys::Tab, AcceptKeys::TabOrEnter })
    {
        QCOMPARE(PredictiveKeyMap::getAcceptKeys(PredictiveKeyMap::getAcceptKeysValue(keys)), keys);
    }
}

// Real word lists ---------------------------------------------------------------

void PredictiveTextTest::frenchFirstSuggestion_data()
{
    QTest::addColumn<QStringList>("context");
    QTest::addColumn<QString>("prefix");
    QTest::addColumn<QString>("first");

    // Frequency order
    QTest::newRow("com") << QStringList() << "com" << "comme";
    QTest::newRow("pou") << QStringList() << "pou" << "pour"; // one letter added: allowed
    // Verb agreement
    QTest::newRow("je mang") << QStringList({ "je" }) << "mang" << "mange";
    QTest::newRow("tu mang") << QStringList({ "tu" }) << "mang" << "manges";
    QTest::newRow("nous mang") << QStringList({ "nous" }) << "mang" << "mangeons";
    QTest::newRow("vous mang") << QStringList({ "vous" }) << "mang" << "mangez";
    QTest::newRow("ils mang") << QStringList({ "ils" }) << "mang" << "mangent";
    QTest::newRow("j'ai mang") << QStringList({ "j'ai" }) << "mang" << "mangé";
    QTest::newRow("elle est arriv") << QStringList({ "elle", "est" }) << "arriv" << "arrivé";
    QTest::newRow("il faut mang") << QStringList({ "il", "faut" }) << "mang" << "manger";
    QTest::newRow("je vais fai") << QStringList({ "je", "vais" }) << "fai" << "faire";
    QTest::newRow("nous som") << QStringList({ "nous" }) << "som" << "sommes";
    QTest::newRow("vous fai") << QStringList({ "vous" }) << "fai" << "faites";
    // Right after an elided word
    QTest::newRow("j'") << QStringList() << "j'" << "j'ai";
    QTest::newRow("qu'") << QStringList() << "qu'" << "qu'il";
    QTest::newRow("n'") << QStringList() << "n'" << "n'est";
    QTest::newRow("c'") << QStringList() << "c'" << "c'est";
    QTest::newRow("l'arb") << QStringList() << "l'arb" << "l'arbre";
    QTest::newRow("J’a") << QStringList() << QStringLiteral("J’a") << QStringLiteral("J’ai");
}

void PredictiveTextTest::frenchFirstSuggestion()
{
    QFETCH(QStringList, context);
    QFETCH(QString, prefix);
    QFETCH(QString, first);

    PredictiveEngine engine;
    engine.setMaximumSuggestions(6);
    engine.setWordList(FR, m_french);
    QCOMPARE(engine.suggest(prefix, context, FR).value(0), first);
}

void PredictiveTextTest::frenchRareProperNounsNotFirst()
{
    PredictiveEngine engine;
    engine.setMaximumSuggestions(6);
    engine.setWordList(FR, m_french);
    for (const QString prefix : { "con", "com" })
    {
        const QString first = engine.suggest(prefix, {}, FR).value(0);
        QVERIFY2(first != "conan" && first != "condé", qPrintable(first));
    }
}

void PredictiveTextTest::frenchElisionNeverOffersForbiddenForms()
{
    PredictiveEngine engine;
    engine.setMaximumSuggestions(6);
    engine.setWordList(FR, m_french);
    QVERIFY(!engine.suggest("l'arb", {}, FR).contains("l'arbres"));
    for (const QString& word : engine.suggest("l'", {}, FR))
    {
        QVERIFY2(!word.startsWith("l'c"), qPrintable(word));
    }

    // Speed: the suggestions for a key take much less than a millisecond
    QElapsedTimer timer;
    timer.start();
    int count = 0;
    for (const QString prefix : { "pré", "prédi", "l'", "man", "j'a", "con", "aujourd" })
    {
        for (int i = 0; i < 20; ++i, ++count)
        {
            engine.suggest(prefix, { "nous" }, FR);
        }
    }
    qInfo("French suggestions: %.3f ms per key", double(timer.nsecsElapsed()) / 1e6 / count);
}

void PredictiveTextTest::frenchObjectPronounThenVerb()
{
    PredictiveEngine engine;
    engine.setMaximumSuggestions(6);
    engine.setWordList(FR, m_french);
    const QString first = engine.suggest("l'", { "je" }, FR).value(0);
    QVERIFY2(first == "l'ai" || first == "l'aime" || first == "l'avais", qPrintable(first));
}

void PredictiveTextTest::englishWordList()
{
    PredictiveEngine engine;
    engine.setMaximumSuggestions(6);
    engine.setWordList(EN, m_english);
    QVERIFY(!m_english->hasGrammar());
    // The English word list has no frequencies (0, or 1 for the dictionary roots):
    // the shorter words come first
    QCOMPARE(engine.suggest("tomo", {}, EN).mid(0, 3), QStringList({ "tomogram", "tomorrow", "tomograph" }));
    QCOMPARE(engine.suggest("Tomo", {}, EN).value(1), QString("Tomorrow"));
    QCOMPARE(engine.suggest("l'arb", {}, EN), QStringList());
}

QTEST_APPLESS_MAIN(PredictiveTextTest)

#include "tst_predictivetexttest.moc"
