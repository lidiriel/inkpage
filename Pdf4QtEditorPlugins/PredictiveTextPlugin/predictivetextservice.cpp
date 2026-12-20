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

#include "predictivetextservice.h"
#include "predictivetextcontroller.h"

#include "pdfapplicationtranslator.h"

#include <QApplication>
#include <QDir>
#include <QLocale>
#include <QTextEdit>
#include <QtConcurrent/QtConcurrentRun>

namespace pdfplugin
{

PredictiveTextService::PredictiveTextService(const QString& dataDirectory, QObject* parent) :
    QObject(parent),
    m_dataDirectory(dataDirectory),
    m_language(getDefaultLanguage())
{
    // The engine returns all the words reached by scrolling the list
    m_engine.setMaximumSuggestions(30);

    connect(&m_loading, &QFutureWatcher<LoadResult>::finished, this, &PredictiveTextService::onWordListLoaded);
}

PredictiveTextService::~PredictiveTextService()
{
    removeControllers();
}

QString PredictiveTextService::getDefaultDataDirectory()
{
    return QDir(QCoreApplication::applicationDirPath() + QStringLiteral("/") + QStringLiteral(PREDICTIVE_TEXT_DATA_RELATIVE_PATH)).absolutePath();
}

QString PredictiveTextService::getDefaultLanguage()
{
    pdf::PDFApplicationTranslator translator;
    translator.loadSettings();

    switch (translator.getLanguage())
    {
        case pdf::PDFApplicationTranslator::E_LANGUAGE_FRENCH:
            return QStringLiteral("fr_FR");

        case pdf::PDFApplicationTranslator::E_LANGUAGE_AUTOMATIC_SELECTION:
            return QLocale::system().language() == QLocale::French ? QStringLiteral("fr_FR") : QStringLiteral("en_US");

        default:
            break;
    }
    return QStringLiteral("en_US");
}

void PredictiveTextService::applySettings(const PredictiveTextSettings& settings)
{
    PredictiveTextSettings normalized = settings;
    normalized.normalize();

    m_engine.setMinimumPrefix(normalized.minimumLetters);
    m_engine.setMaximumSuggestions(normalized.maximumWords);
    setVisibleRows(normalized.visibleWords);
    setAcceptKeys(normalized.acceptKeys);
    setLanguage(normalized.getEffectiveLanguage());
    setEnabled(normalized.enabled);
}

void PredictiveTextService::setEnabled(bool enabled)
{
    if (m_enabled == enabled)
    {
        return;
    }

    m_enabled = enabled;
    if (m_enabled)
    {
        connect(qApp, &QApplication::focusChanged, this, &PredictiveTextService::onFocusChanged);

        // The word list is ready before the first word is typed
        loadWordList(m_language);

        // The focus may be already in an editor
        onFocusChanged(nullptr, QApplication::focusWidget());
    }
    else
    {
        disconnect(qApp, &QApplication::focusChanged, this, &PredictiveTextService::onFocusChanged);
        removeControllers();
    }
}

void PredictiveTextService::setLanguage(const QString& language)
{
    if (m_language == language)
    {
        return;
    }

    m_language = language;
    if (m_enabled)
    {
        loadWordList(m_language);
    }
}

void PredictiveTextService::loadWordList(const QString& language)
{
    if (m_engine.isLoaded(language) || m_failedLanguages.contains(language) || m_loadingLanguage == language || m_pendingLanguages.contains(language))
    {
        return;
    }

    m_pendingLanguages << language;
    loadNextWordList();
}

void PredictiveTextService::loadNextWordList()
{
    if (m_loading.isRunning() || m_pendingLanguages.isEmpty())
    {
        return;
    }

    m_loadingLanguage = m_pendingLanguages.takeFirst();
    const QString dataDirectory = m_dataDirectory;
    const QString language = m_loadingLanguage;
    m_loading.setFuture(QtConcurrent::run([dataDirectory, language]()
    {
        LoadResult result;
        result.language = language;
        result.wordList = PredictiveEngine::loadWordList(dataDirectory, language, &result.errorMessage);
        return result;
    }));
}

void PredictiveTextService::onWordListLoaded()
{
    const LoadResult result = m_loading.result();
    m_loadingLanguage.clear();

    if (result.wordList)
    {
        m_engine.setWordList(result.language, result.wordList);
        Q_EMIT wordListLoaded(result.language);
    }
    else
    {
        // Not tried again at every key
        m_failedLanguages.insert(result.language);
        qWarning("Predictive Text: the word list %s cannot be read from %s: %s", qPrintable(result.language), qPrintable(m_dataDirectory), qPrintable(result.errorMessage));
    }

    loadNextWordList();
}

bool PredictiveTextService::isMarkedEditor(const QWidget* widget)
{
    return widget && qobject_cast<const QTextEdit*>(widget) && widget->property(EDITOR_PROPERTY).isValid();
}

void PredictiveTextService::onFocusChanged(QWidget* oldWidget, QWidget* newWidget)
{
    Q_UNUSED(oldWidget);

    if (isMarkedEditor(newWidget))
    {
        attach(static_cast<QTextEdit*>(newWidget));
    }
}

void PredictiveTextService::attach(QTextEdit* editor)
{
    if (!m_enabled || !editor)
    {
        return;
    }

    PredictiveTextController* controller = editor->findChild<PredictiveTextController*>(QString(), Qt::FindDirectChildrenOnly);
    if (!controller)
    {
        controller = new PredictiveTextController(editor, this);
        m_controllers.removeAll(nullptr);
        m_controllers << controller;
    }

    // The controller sees the keys before the other event filters of the
    // editor (the last installed filter is the first called): Esc closes the
    // list, it does not end the editing of an inline text
    editor->installEventFilter(controller);
}

void PredictiveTextService::removeControllers()
{
    for (const QPointer<PredictiveTextController>& controller : std::as_const(m_controllers))
    {
        delete controller.data();
    }
    m_controllers.clear();
}

}   // namespace pdfplugin
