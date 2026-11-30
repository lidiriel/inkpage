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

#include "pdfocrquicksettings.h"
#include "pdfocrdocumentdialog.h"

#include <QSettings>

#include <algorithm>
#include <cmath>

#include "pdfdbgheap.h"

namespace pdfviewer
{

void PDFOCRQuickSettings::readSettings(QSettings& settings)
{
    const PDFOCRQuickSettings defaultSettings;

    settings.beginGroup("OCRQuick");

    language1 = settings.value("language1", defaultSettings.language1).toString();
    if (!language1.isEmpty() && !pdf::PDFOCRConfiguration::isValidLanguageIdentifier(language1))
    {
        language1 = defaultSettings.language1;
    }

    language2 = settings.value("language2", defaultSettings.language2).toString();
    if (!language2.isEmpty() && !pdf::PDFOCRConfiguration::isValidLanguageIdentifier(language2))
    {
        language2 = defaultSettings.language2;
    }

    pageSize = parsePageSizeIdentifier(settings.value("pageSize", getPageSizeIdentifier(defaultSettings.pageSize)).toString());

    bool isDpiValid = false;
    dpi = settings.value("dpi", defaultSettings.dpi).toInt(&isDpiValid);
    if (!isDpiValid || dpi < pdf::PDFOCRConfiguration::MinimumDpi || dpi > pdf::PDFOCRConfiguration::MaximumDpi)
    {
        dpi = defaultSettings.dpi;
    }

    profile = pdf::PDFOCRConfiguration::parseProfileIdentifier(settings.value("profile", pdf::PDFOCRConfiguration::getProfileIdentifier(defaultSettings.profile)).toString());
    autoOrientation = settings.value("autoOrientation", defaultSettings.autoOrientation).toBool();
    deskew = settings.value("deskew", defaultSettings.deskew).toBool();
    pages = settings.value("currentPageOnly", defaultSettings.pages == PageScope::CurrentPage).toBool() ? PageScope::CurrentPage : PageScope::AllPages;
    compressImages = settings.value("compressImages", defaultSettings.compressImages).toBool();

    settings.endGroup();
}

void PDFOCRQuickSettings::writeSettings(QSettings& settings) const
{
    settings.beginGroup("OCRQuick");
    settings.setValue("language1", language1);
    settings.setValue("language2", language2);
    settings.setValue("pageSize", getPageSizeIdentifier(pageSize));
    settings.setValue("dpi", dpi);
    settings.setValue("profile", pdf::PDFOCRConfiguration::getProfileIdentifier(profile));
    settings.setValue("autoOrientation", autoOrientation);
    settings.setValue("deskew", deskew);
    settings.setValue("currentPageOnly", pages == PageScope::CurrentPage);
    settings.setValue("compressImages", compressImages);
    settings.endGroup();
}

QStringList PDFOCRQuickSettings::getLanguages(const LanguageCheck& isInstalled) const
{
    QStringList languages;

    QString first = language1;
    if (first.isEmpty())
    {
        first = PDFOCRDocumentDialog::getLanguageSuggestion();
        if (isInstalled && !isInstalled(first))
        {
            first = QStringLiteral("eng");
        }
    }
    languages << first;

    if (!language2.isEmpty() && !languages.contains(language2))
    {
        languages << language2;
    }

    return languages;
}

pdf::PDFOCRConfiguration PDFOCRQuickSettings::toConfiguration(const LanguageCheck& isInstalled) const
{
    pdf::PDFOCRConfiguration configuration;
    configuration.languages = getLanguages(isInstalled);
    configuration.profile = profile;
    configuration.layout = pdf::PDFOCRLayout::Automatic;
    configuration.dpi = dpi;
    configuration.preprocessing.autoOrientation = autoOrientation;
    configuration.preprocessing.deskew = deskew;
    configuration.existingTextPolicy = pdf::PDFOCRExistingTextPolicy::OnlyPagesWithoutText;
    configuration.compression.mode = compressImages ? pdf::PDFOCRCompressionMode::Lossless : pdf::PDFOCRCompressionMode::Off;
    return configuration;
}

const std::vector<int>& PDFOCRQuickSettings::getResolutions()
{
    static const std::vector<int> resolutions = { 150, 200, 300, 400, 600 };
    return resolutions;
}

const std::vector<PDFOCRQuickSettings::PageSize>& PDFOCRQuickSettings::getPageSizes()
{
    static const std::vector<PageSize> pageSizes = { PageSize::Closest, PageSize::Original, PageSize::A3, PageSize::A4, PageSize::A5, PageSize::Letter, PageSize::Legal };
    return pageSizes;
}

QString PDFOCRQuickSettings::getPageSizeName(PageSize pageSize)
{
    switch (pageSize)
    {
        case PageSize::Closest:
            return tr("Closest standard size");
        case PageSize::Original:
            return tr("Size of the page in the document");
        case PageSize::A3:
            return tr("A3");
        case PageSize::A4:
            return tr("A4");
        case PageSize::A5:
            return tr("A5");
        case PageSize::Letter:
            return tr("Letter");
        case PageSize::Legal:
            return tr("Legal");
    }

    return QString();
}

QSizeF PDFOCRQuickSettings::getPageSizeInPoints(PageSize pageSize)
{
    switch (pageSize)
    {
        case PageSize::Closest:
        case PageSize::Original:
            return QSizeF();
        case PageSize::A3:
            return QSizeF(841.89, 1190.55);
        case PageSize::A4:
            return QSizeF(595.28, 841.89);
        case PageSize::A5:
            return QSizeF(419.53, 595.28);
        case PageSize::Letter:
            return QSizeF(612.0, 792.0);
        case PageSize::Legal:
            return QSizeF(612.0, 1008.0);
    }

    return QSizeF();
}

PDFOCRQuickSettings::PageSize PDFOCRQuickSettings::getEffectivePageSize(PageSize pageSize, QSizeF pageSizeInPoints)
{
    if (pageSize != PageSize::Closest)
    {
        return pageSize;
    }

    const double shortSide = qMin(pageSizeInPoints.width(), pageSizeInPoints.height());
    const double longSide = qMax(pageSizeInPoints.width(), pageSizeInPoints.height());
    if (!(shortSide > 0.0) || !std::isfinite(longSide))
    {
        return PageSize::Original;
    }

    // A page up to A3 has a plausible size: it is kept
    const QSizeF a3 = getPageSizeInPoints(PageSize::A3);
    if (shortSide <= a3.width() * 1.1 && longSide <= a3.height() * 1.1)
    {
        return PageSize::Original;
    }

    // A larger page is a scan saved as 1 pixel = 1 point: its paper is the standard
    // paper with the nearest proportions (A4 stands for the whole A series)
    const double ratio = longSide / shortSide;
    PageSize closest = PageSize::Original;
    double closestDifference = 0.05;
    for (const PageSize candidate : { PageSize::A4, PageSize::Letter, PageSize::Legal })
    {
        const QSizeF size = getPageSizeInPoints(candidate);
        const double difference = qAbs(ratio / (size.height() / size.width()) - 1.0);
        if (difference < closestDifference)
        {
            closestDifference = difference;
            closest = candidate;
        }
    }
    return closest;
}

double PDFOCRQuickSettings::getResolutionScale(PageSize pageSize, QSizeF pageSizeInPoints)
{
    const QSizeF paper = getPageSizeInPoints(getEffectivePageSize(pageSize, pageSizeInPoints));
    if (!paper.isValid() || !(pageSizeInPoints.width() > 0.0) || !(pageSizeInPoints.height() > 0.0))
    {
        return 1.0;
    }

    // The paper in the orientation of the page; the scale keeps the area of the paper
    const bool isLandscape = pageSizeInPoints.width() > pageSizeInPoints.height();
    const QSizeF orientedPaper = isLandscape ? paper.transposed() : paper;
    const double scale = std::sqrt((orientedPaper.width() * orientedPaper.height()) / (pageSizeInPoints.width() * pageSizeInPoints.height()));
    return std::isfinite(scale) && scale > 0.0 ? scale : 1.0;
}

QString PDFOCRQuickSettings::getPageSizeIdentifier(PageSize pageSize)
{
    switch (pageSize)
    {
        case PageSize::Closest:
            return QStringLiteral("closest");
        case PageSize::Original:
            return QStringLiteral("original");
        case PageSize::A3:
            return QStringLiteral("a3");
        case PageSize::A4:
            return QStringLiteral("a4");
        case PageSize::A5:
            return QStringLiteral("a5");
        case PageSize::Letter:
            return QStringLiteral("letter");
        case PageSize::Legal:
            return QStringLiteral("legal");
    }

    return QString();
}

PDFOCRQuickSettings::PageSize PDFOCRQuickSettings::parsePageSizeIdentifier(const QString& identifier)
{
    const std::vector<PageSize>& pageSizes = getPageSizes();
    auto it = std::find_if(pageSizes.cbegin(), pageSizes.cend(), [&identifier](PageSize pageSize) { return getPageSizeIdentifier(pageSize) == identifier; });
    return it != pageSizes.cend() ? *it : PageSize::Closest;
}

}   // namespace pdfviewer
