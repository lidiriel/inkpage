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

#ifndef PREDICTIVETEXTSERVICE_H
#define PREDICTIVETEXTSERVICE_H

#include "predictiveengine.h"
#include "predictivekeymap.h"
#include "predictivetextsettings.h"

#include <QFutureWatcher>
#include <QObject>
#include <QPointer>
#include <QSet>

#include <memory>

class QTextEdit;
class QWidget;

namespace pdfplugin
{

class PredictiveTextController;

/// Predictive text of the editors of the application: the engine and its word
/// lists (loaded in a background thread), the settings, and the editors.
///
/// The editors offering predictions are marked by the dynamic property
/// \ref EDITOR_PROPERTY (its value is false while the predictions are not
/// possible, for example for a vertical inline text). When such an editor gets
/// the focus, a \ref PredictiveTextController is attached to it.
class PredictiveTextService : public QObject
{
    Q_OBJECT

public:
    /// Dynamic property of the editors (QTextEdit) offering predictions
    static constexpr const char* EDITOR_PROPERTY = "inkpagePredictiveText";

    explicit PredictiveTextService(const QString& dataDirectory, QObject* parent);
    virtual ~PredictiveTextService() override;

    /// Default data directory: share/inkpage/predictive next to the application
    static QString getDefaultDataDirectory();

    /// Language used by default: French when the interface is in French, else English
    static QString getDefaultLanguage();

    /// Applies the settings: language, keys, numbers of letters and words, and
    /// turns the predictions on or off
    void applySettings(const PredictiveTextSettings& settings);

    bool isEnabled() const { return m_enabled; }

    /// Turns the predictions on or off. When they are on, the focus of the
    /// application is followed, and the marked editors get a controller.
    void setEnabled(bool enabled);

    /// Language of the predictions, such as "fr_FR"
    const QString& getLanguage() const { return m_language; }
    void setLanguage(const QString& language);

    PredictiveKeyMap::AcceptKeys getAcceptKeys() const { return m_acceptKeys; }
    void setAcceptKeys(PredictiveKeyMap::AcceptKeys acceptKeys) { m_acceptKeys = acceptKeys; }

    /// Rows visible in the list (1 to 9: Alt+1...Alt+9)
    int getVisibleRows() const { return m_visibleRows; }
    void setVisibleRows(int visibleRows) { m_visibleRows = qBound(1, visibleRows, 9); }

    PredictiveEngine& getEngine() { return m_engine; }
    const PredictiveEngine& getEngine() const { return m_engine; }

    /// Starts loading the word list of the language in a background thread, if
    /// it is not loaded or being loaded. \ref wordListLoaded is emitted when it
    /// is ready.
    void loadWordList(const QString& language);

    /// True, if the word list of the language cannot be read
    bool hasFailed(const QString& language) const { return m_failedLanguages.contains(language); }

    /// Attaches a controller to the editor (if it has none), as when it gets the focus
    void attach(QTextEdit* editor);

    /// True, if the editor is marked as offering predictions (it may be off for now)
    static bool isMarkedEditor(const QWidget* widget);

signals:
    void wordListLoaded(const QString& language);

private:
    struct LoadResult
    {
        QString language;
        std::shared_ptr<const PredictiveWordList> wordList;
        QString errorMessage;
    };

    void onFocusChanged(QWidget* oldWidget, QWidget* newWidget);
    void onWordListLoaded();
    void loadNextWordList();
    void removeControllers();

    QString m_dataDirectory;
    PredictiveEngine m_engine;
    bool m_enabled = false;
    QString m_language;
    PredictiveKeyMap::AcceptKeys m_acceptKeys = PredictiveKeyMap::AcceptKeys::Enter;
    int m_visibleRows = 6;

    QFutureWatcher<LoadResult> m_loading;
    QString m_loadingLanguage;
    QStringList m_pendingLanguages;
    QSet<QString> m_failedLanguages;
    QList<QPointer<PredictiveTextController>> m_controllers;
};

}   // namespace pdfplugin

#endif // PREDICTIVETEXTSERVICE_H
