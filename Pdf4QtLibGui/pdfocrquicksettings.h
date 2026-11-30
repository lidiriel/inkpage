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

#ifndef PDFOCRQUICKSETTINGS_H
#define PDFOCRQUICKSETTINGS_H

#include "pdfviewerglobal.h"
#include "pdfocrconfiguration.h"

#include <QCoreApplication>
#include <QSizeF>
#include <QString>
#include <QStringList>

#include <functional>
#include <vector>

class QSettings;

namespace pdfviewer
{

/// Default options of the simplified OCR (Edit > Recognize Text): the open document
/// is recognized in one click with these options, set in Tools > Options > OCR.
/// The full dialog (Recognize Text (Advanced)) keeps its own settings.
struct PDF4QTLIBGUILIBSHARED_EXPORT PDFOCRQuickSettings
{
    Q_DECLARE_TR_FUNCTIONS(pdfviewer::PDFOCRQuickSettings)

public:
    /// Pages recognized by the simplified OCR
    enum class PageScope
    {
        AllPages,
        CurrentPage
    };

    /// Size of the paper of the scanned page. It is used to compute the resolution of
    /// the recognition, the page itself is not changed: a scan whose page size in points
    /// is wrong (for example 1 pixel saved as 1 point) is rendered as a page of this
    /// size, so the text has the right size in pixels for the engine.
    enum class PageSize
    {
        Closest,    ///< Closest standard size by the proportions of the page (A4 for the ISO A series)
        Original,   ///< Size of the page in the document (no correction)
        A3,
        A4,
        A5,
        Letter,
        Legal
    };

    /// First language; empty = language of the user interface, when its model is
    /// installed, English otherwise
    QString language1;

    /// Second language; empty = none
    QString language2;

    PageSize pageSize = PageSize::Closest;
    int dpi = 300;
    pdf::PDFOCRModelProfile profile = pdf::PDFOCRModelProfile::Fast;
    bool autoOrientation = true;
    bool deskew = true;
    PageScope pages = PageScope::AllPages;

    /// The scanned images of the recognized pages are compressed without loss
    bool compressImages = false;

    bool operator==(const PDFOCRQuickSettings&) const = default;

    /// Reads the settings from the group "OCRQuick" (missing or invalid values: defaults)
    void readSettings(QSettings& settings);

    /// Writes the settings into the group "OCRQuick"
    void writeSettings(QSettings& settings) const;

    /// Checks whether the model of a language is installed (engine, language, profile)
    using LanguageCheck = std::function<bool(const QString& language)>;

    /// Returns the languages of the recognition: the first language (resolved, if
    /// automatic) and the second one, without duplicates. The check is optional; with
    /// it, the automatic first language falls back to English, when the model of the
    /// language of the interface is not installed.
    QStringList getLanguages(const LanguageCheck& isInstalled = LanguageCheck()) const;

    /// Returns the configuration of the recognition for these settings (page size
    /// excepted, it is applied per page, see getPageSizeInPoints)
    pdf::PDFOCRConfiguration toConfiguration(const LanguageCheck& isInstalled = LanguageCheck()) const;

    /// Standard resolutions offered in the options
    static const std::vector<int>& getResolutions();

    /// Page sizes in the order of the options
    static const std::vector<PageSize>& getPageSizes();

    /// Returns the name of the page size (translated)
    static QString getPageSizeName(PageSize pageSize);

    /// Returns the size in points (portrait) of a fixed page size, an empty size for
    /// Closest and Original
    static QSizeF getPageSizeInPoints(PageSize pageSize);

    /// Returns the paper of a page of the given size (in points, user unit applied): the
    /// fixed size, or for Closest the standard paper of a page larger than A3 (a scan
    /// saved as 1 pixel = 1 point) with the nearest proportions. Original = no correction.
    static PageSize getEffectivePageSize(PageSize pageSize, QSizeF pageSizeInPoints);

    /// Returns the scale of the resolution, so the page is rendered as its paper
    /// (1.0 = no correction)
    static double getResolutionScale(PageSize pageSize, QSizeF pageSizeInPoints);

    /// Returns the identifier of the page size used in the settings
    static QString getPageSizeIdentifier(PageSize pageSize);

    /// Parses the identifier of the page size, the default (Closest) for an unknown one
    static PageSize parsePageSizeIdentifier(const QString& identifier);
};

}   // namespace pdfviewer

#endif // PDFOCRQUICKSETTINGS_H
