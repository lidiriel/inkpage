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

#include "pdfocrquickrecognizer.h"
#include "pdfocrapplyprocessor.h"
#include "pdfocrengine.h"
#include "pdfocrmodelmanager.h"
#include "pdfocrsession.h"
#include "pdfpage.h"
#include "pdfcatalog.h"

#include <cmath>
#include <numeric>

#include "pdfdbgheap.h"

namespace pdfviewer
{

QString PDFOCRQuickRecognizer::Output::getSummary() const
{
    if (!errorMessage.isEmpty())
    {
        return errorMessage;
    }

    QStringList lines;
    if (cancelled)
    {
        lines << tr("The recognition was cancelled, the document is not changed.");
    }
    else if (writtenPages > 0)
    {
        lines << tr("The text of %n page(s) was recognized (%1 words), it is in the layer \"text (OCR)\".", nullptr, writtenPages).arg(wordCount);
    }
    else
    {
        lines << tr("No text was added to the document.");
    }

    if (skippedPages > 0)
    {
        lines << tr("%n page(s) skipped: they already contain text or need a decision in Recognize Text (Advanced).", nullptr, skippedPages);
    }
    if (failedPages > 0)
    {
        lines << tr("The recognition of %n page(s) failed.", nullptr, failedPages);
    }
    if (uncertainWords > 0)
    {
        lines << tr("%n word(s) are uncertain (confidence below the review threshold).", nullptr, uncertainWords);
    }

    return lines.join(QChar('\n'));
}

pdf::PDFOCRConfiguration PDFOCRQuickRecognizer::createConfiguration(const Input& input, QStringList* warnings)
{
    pdf::PDFOCRConfiguration configuration;
    if (input.modelManager)
    {
        const QString engineId = configuration.engineId;
        const pdf::PDFOCRModelProfile profile = input.settings.profile;
        configuration = input.settings.toConfiguration([&input, &engineId, profile](const QString& language) { return input.modelManager->isLanguageUsable(engineId, language, profile); });

        if (configuration.preprocessing.autoOrientation && !input.modelManager->isOrientationDataUsable(configuration.engineId, configuration.profile))
        {
            configuration.preprocessing.autoOrientation = false;
            if (warnings)
            {
                *warnings << tr("The orientation data are not installed (system package tesseract-ocr-osd): the orientation of the pages was not detected.");
            }
        }
    }
    else
    {
        configuration = input.settings.toConfiguration();
    }

    return configuration;
}

std::map<pdf::PDFInteger, double> PDFOCRQuickRecognizer::getPageResolutions(const Input& input, const std::vector<pdf::PDFInteger>& pages)
{
    std::map<pdf::PDFInteger, double> resolutions;
    if (!input.document)
    {
        return resolutions;
    }

    const pdf::PDFCatalog* catalog = input.document->getCatalog();
    const double dpi = input.settings.dpi;
    for (const pdf::PDFInteger pageIndex : pages)
    {
        const pdf::PDFPage* page = catalog->getPage(pageIndex);
        if (!page)
        {
            continue;
        }

        // Size of the page as it is rendered (rotation and user unit)
        const double userUnit = page->getUserUnit() > 0.0 && std::isfinite(page->getUserUnit()) ? page->getUserUnit() : 1.0;
        const QSizeF size = page->getRotatedCropBox().size() * userUnit;
        const double scale = PDFOCRQuickSettings::getResolutionScale(input.settings.pageSize, size);
        const double pageDpi = qBound(pdf::PDFOCRConfiguration::MinimumDpi, double(qRound(dpi * scale)), pdf::PDFOCRConfiguration::MaximumDpi);
        if (qAbs(pageDpi - dpi) >= 1.0)
        {
            resolutions[pageIndex] = pageDpi;
        }
    }

    return resolutions;
}

QString PDFOCRQuickRecognizer::checkPrerequisites(const Input& input)
{
    if (!input.document || input.document->getCatalog()->getPageCount() == 0)
    {
        return tr("The document has no page.");
    }

    if (!input.modelManager)
    {
        return tr("The language models are not available.");
    }

    const pdf::PDFOCRConfiguration configuration = createConfiguration(input, nullptr);
    std::shared_ptr<pdf::PDFOCREngineFactory> factory = pdf::PDFOCREngineRegistry::getInstance()->getFactory(configuration.engineId);
    QString reason;
    if (!factory || !factory->isAvailable(&reason))
    {
        return tr("The OCR engine is not available. %1").arg(reason);
    }

    if (factory->usesManagedModels())
    {
        const QStringList missing = input.modelManager->getMissingModels(configuration.engineId, configuration.languages, configuration.profile);
        if (!missing.isEmpty())
        {
            return tr("The language models are not installed: %1. Install them (tesseract-ocr-* system packages, or Manage OCR Languages), or choose other languages in Tools > Options > OCR.").arg(missing.join(QStringLiteral(", ")));
        }
    }

    const QStringList errors = configuration.validate();
    if (!errors.isEmpty())
    {
        return errors.join(QChar('\n'));
    }

    // The writing into the document: permissions, certification. A signed document is
    // left to the advanced dialog, which explains the consequences for the signatures.
    const pdf::PDFOCRApplyProcessor::Context context = pdf::PDFOCRApplyProcessor::createContext(input.document, input.fileName);
    const QString permissionError = pdf::PDFOCRApplyProcessor::checkPermissions(context, pdf::PDFOCRApplyProcessor::OutputMode::ModifyDocument);
    if (!permissionError.isEmpty())
    {
        return permissionError;
    }
    if (context.hasSignatures || context.isCertified())
    {
        return tr("The document is signed. Use Recognize Text (Advanced), which shows how the signatures are affected.");
    }

    return QString();
}

PDFOCRQuickRecognizer::Output PDFOCRQuickRecognizer::run(const Input& input,
                                                         const pdf::PDFOCRDocumentRunner::ProgressCallback& progress,
                                                         const pdf::PDFOperationControl* operationControl)
{
    Output output;
    output.errorMessage = checkPrerequisites(input);
    if (!output.errorMessage.isEmpty())
    {
        return output;
    }

    // Recognition (the pages with text are skipped, nothing is decided silently)
    pdf::PDFOCRDocumentRunner::Settings settings;
    settings.configuration = createConfiguration(input, &output.details);
    if (input.settings.pages == PDFOCRQuickSettings::PageScope::CurrentPage)
    {
        settings.pages = { qBound(pdf::PDFInteger(0), input.currentPage, pdf::PDFInteger(input.document->getCatalog()->getPageCount()) - 1) };
    }
    // Resolution corrected by the page size of the options
    std::vector<pdf::PDFInteger> pages = settings.pages;
    if (pages.empty())
    {
        pages.resize(input.document->getCatalog()->getPageCount());
        std::iota(pages.begin(), pages.end(), pdf::PDFInteger(0));
    }
    for (const auto& [pageIndex, pageDpi] : getPageResolutions(input, pages))
    {
        pdf::PDFOCRPageOverride pageOverride;
        pageOverride.dpi = pageDpi;
        settings.pageOverrides[pageIndex] = pageOverride;
        output.details << tr("Page %1: recognized at %2 DPI, the page size of the options is used for the resolution.").arg(pageIndex + 1).arg(qRound(pageDpi));
    }

    settings.decisionPolicy = pdf::PDFOCRDocumentRunner::DecisionPolicy::Skip;
    settings.allowReducedResolution = true;
    settings.modelManager = input.modelManager;
    settings.cms = input.cms;
    settings.fileName = input.fileName;

    const pdf::PDFOCRDocumentRunner::Result result = pdf::PDFOCRDocumentRunner::run(input.document, settings, progress, operationControl);
    output.details << result.warnings;
    if (result.cancelled)
    {
        output.cancelled = true;
        return output;
    }
    if (!result.errorMessage.isEmpty())
    {
        output.errorMessage = result.errorMessage;
        return output;
    }

    for (const pdf::PDFOCRDocumentRunner::PageRecord& record : result.records)
    {
        if (record.source == pdf::PDFOCRDocumentRunner::PageSource::Skipped)
        {
            ++output.skippedPages;
            if (!record.message.isEmpty())
            {
                output.details << tr("Page %1: %2").arg(record.pageLabel.isEmpty() ? QString::number(record.pageIndex + 1) : record.pageLabel, record.message);
            }
        }
        else if (record.state == pdf::PDFOCRPageState::Error || record.state == pdf::PDFOCRPageState::Cancelled)
        {
            ++output.failedPages;
            if (!record.message.isEmpty())
            {
                output.details << tr("Page %1: %2").arg(record.pageLabel.isEmpty() ? QString::number(record.pageIndex + 1) : record.pageLabel, record.message);
            }
        }
    }

    if (result.getResultPageCount() == 0)
    {
        return output;
    }

    // Writing into the document (one new version of the document, one undo step)
    pdf::PDFOCRDocumentRunner::WriteOptions writeOptions;
    writeOptions.sourceFileName = input.fileName;
    writeOptions.compression = settings.configuration.compression;
    writeOptions.memoryBudget = settings.configuration.memoryBudget;

    pdf::PDFOCRApplyProcessor::Plan plan;
    const pdf::PDFOCRApplyProcessor::Result applyResult = pdf::PDFOCRDocumentRunner::writeDocument(input.document, result, writeOptions, &plan, operationControl);
    if (!applyResult.isSuccess())
    {
        // Nothing to write (for example, no text was found on the recognized pages) is not an error
        if (!plan.hasRequests() && !plan.excluded.isEmpty())
        {
            output.details << plan.excluded;
            return output;
        }

        output.errorMessage = applyResult.errorMessage;
        return output;
    }

    output.document = applyResult.document;
    output.writtenPages = int(applyResult.report.writtenPages.size());
    output.wordCount = applyResult.report.writtenWords;
    output.uncertainWords = plan.uncertainWords;
    output.details << applyResult.report.messages;
    return output;
}

}   // namespace pdfviewer
