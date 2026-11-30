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

#ifndef PDFOCREXTERNALTEXTLAYER_H
#define PDFOCREXTERNALTEXTLAYER_H

#include "pdfglobal.h"

#include <QByteArray>

#include <vector>

namespace pdf
{
class PDFDocument;
class PDFDocumentBuilder;

/// Text recognized by another application (OCRmyPDF, Tesseract, scanner software...):
/// invisible text (text rendering mode 3) written over the scanned images, without a
/// layer. It is put into the layer "text (OCR)" of the text layer writer, so it is
/// shown in the Layers page like the text recognized by inkpage. Two forms are found:
///   - a form XObject of the page, which draws only invisible text (OCRmyPDF): the
///     form gets the optional content entry /OC, its content is not changed,
///   - text objects (BT ... ET) of the page content, which show only invisible text:
///     they are enclosed in the marked content "/OC /key BDC ... EMC".
/// The visible content and the images are never changed. The own text layer of
/// inkpage is left to the text layer writer, text already in a layer is left as it is.
class PDF4QTLIBCORESHARED_EXPORT PDFOCRExternalTextLayer
{
public:
    PDFOCRExternalTextLayer() = delete;

    struct PageReport
    {
        PDFInteger pageIndex = -1;
        int formCount = 0;          ///< Forms drawing only invisible text
        int textObjectCount = 0;    ///< Text objects of the page content showing only invisible text
    };

    struct Report
    {
        /// Pages with invisible text outside of a layer, ordered by the page index
        std::vector<PageReport> pages;

        bool isEmpty() const { return pages.empty(); }
        int getFormCount() const;
        int getTextObjectCount() const;
    };

    /// Finds the invisible text outside of a layer, the document is not changed
    static Report analyze(const PDFDocument* document);

    /// Puts the invisible text outside of a layer into the layer "text (OCR)"
    /// (created, if the document has none). Returns what was changed.
    static Report apply(PDFDocumentBuilder* builder, const PDFDocument* document);

    /// Returns true, if the content draws invisible text and nothing else (no path
    /// is painted, no image, no shading, no other form, no visible text)
    static bool isInvisibleTextContent(const QByteArray& content);

    /// Encloses the text objects showing only invisible text, which are not already in
    /// an optional content, into "/OC /key BDC ... EMC". Returns the content (unchanged,
    /// if the count is zero). The content of a damaged stream is never changed.
    static QByteArray encloseInvisibleTextObjects(const QByteArray& content, const QByteArray& propertiesKey, int* count);
};

}   // namespace pdf

#endif // PDFOCREXTERNALTEXTLAYER_H
