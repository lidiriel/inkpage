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

#ifndef PDFOCRQUICKRECOGNIZER_H
#define PDFOCRQUICKRECOGNIZER_H

#include "pdfviewerglobal.h"
#include "pdfocrquicksettings.h"
#include "pdfocrdocumentrunner.h"
#include "pdfdocument.h"

#include <QCoreApplication>
#include <QStringList>

#include <map>
#include <vector>

namespace pdf
{
class PDFCMS;
class PDFOCRModelManager;
class PDFOperationControl;
}

namespace pdfviewer
{

/// Simplified OCR (Edit > Recognize Text): the open document is recognized with the
/// default options of Tools > Options > OCR, without the dialog, and the text is written
/// into the document (layer "text (OCR)"). The pages with text are skipped; everything
/// which needs a decision of the user is left to Recognize Text (Advanced).
class PDF4QTLIBGUILIBSHARED_EXPORT PDFOCRQuickRecognizer
{
    Q_DECLARE_TR_FUNCTIONS(pdfviewer::PDFOCRQuickRecognizer)

public:
    struct Input
    {
        const pdf::PDFDocument* document = nullptr;
        QString fileName;
        PDFOCRQuickSettings settings;

        /// Page recognized with the scope "current page"
        pdf::PDFInteger currentPage = 0;

        const pdf::PDFCMS* cms = nullptr;

        /// Installed language models (required)
        pdf::PDFOCRModelManager* modelManager = nullptr;
    };

    struct Output
    {
        /// Document with the text layer, null when the document is not changed
        pdf::PDFDocumentPointer document;

        /// Blocking error (translated), nothing was changed
        QString errorMessage;
        bool cancelled = false;

        int writtenPages = 0;       ///< Pages with the recognized text written
        int skippedPages = 0;       ///< Pages not recognized (existing text, page needing a decision)
        int failedPages = 0;        ///< Pages whose recognition failed
        int wordCount = 0;          ///< Written words
        int uncertainWords = 0;     ///< Words below the review threshold

        /// Reasons of the skipped and failed pages, warnings of the recognition (translated)
        QStringList details;

        /// Returns the summary of the recognition for the user (translated)
        QString getSummary() const;
    };

    /// Returns the configuration of the recognition: the options, with the orientation
    /// detection turned off when the orientation data are not installed (a warning is added)
    static pdf::PDFOCRConfiguration createConfiguration(const Input& input, QStringList* warnings);

    /// Returns the resolution of the pages, whose resolution is corrected by the page size
    /// of the options (rendered as their paper), clamped to the limits of the configuration
    static std::map<pdf::PDFInteger, double> getPageResolutions(const Input& input, const std::vector<pdf::PDFInteger>& pages);

    /// Checks the engine, the language models and the document (signatures, permissions);
    /// returns the reason (translated), why the recognition cannot start, or an empty string
    static QString checkPrerequisites(const Input& input);

    /// Recognizes the pages and writes the text into a new version of the document.
    /// Must be called from a thread with an event loop (the main thread).
    static Output run(const Input& input,
                      const pdf::PDFOCRDocumentRunner::ProgressCallback& progress,
                      const pdf::PDFOperationControl* operationControl);
};

}   // namespace pdfviewer

#endif // PDFOCRQUICKRECOGNIZER_H
