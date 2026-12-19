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

#include "pdfcms.h"
#include "pdfconstants.h"
#include "pdfdocumentbuilder.h"
#include "pdffont.h"
#include "pdfoptionalcontent.h"
#include "pdfredact.h"
#include "pdfrenderer.h"

#include <QtTest>
#include <QImage>
#include <QPainter>

/// Tests of "Create Redacted Document" (Redact plugin): the content under a
/// redaction mark must be removed from the file, not only covered.
class RedactTest : public QObject
{
    Q_OBJECT

private slots:
    void redactedTextIsRemoved();
    void redactedAreaIsFilledWithTheColor();

private:
    /// Page 200 x 200 with the word SECRET (baseline y = 150) and PUBLIC (y = 50),
    /// a redaction mark covers the word SECRET
    static pdf::PDFDocument createDocument();
    static pdf::PDFDocument redact(const pdf::PDFDocument* document, QColor fillColor);
    static QImage renderPage(const pdf::PDFDocument* document);
    static int getDarkPixelCount(const QImage& image, QRect rect);
    static bool containsInDecodedStreams(const pdf::PDFDocument* document, const QByteArray& text);

    /// Areas of the words in the rendered image (y axis from the top)
    static constexpr QRect SECRET_AREA = QRect(10, 20, 180, 40);
    static constexpr QRect PUBLIC_AREA = QRect(10, 120, 180, 40);
};

pdf::PDFDocument RedactTest::createDocument()
{
    pdf::PDFDocumentBuilder builder;
    pdf::PDFObjectReference pageRef = builder.appendPage(QRectF(0, 0, 200, 200));

    QByteArray content = "BT /F1 24 Tf 20 150 Td (SECRET) Tj ET BT /F1 24 Tf 20 50 Td (PUBLIC) Tj ET";

    pdf::PDFDictionaryBuilder streamDictionary;
    streamDictionary.addEntry(pdf::PDFInplaceOrMemoryString(pdf::PDF_STREAM_DICT_LENGTH), pdf::PDFObject::createInteger(content.size()));
    pdf::PDFObjectReference contentRef = builder.addObject(pdf::PDFObject::createStream(pdf::PDFStream(std::move(streamDictionary), std::move(content))));

    pdf::PDFDictionaryBuilder font;
    font.addEntry(pdf::PDFInplaceOrMemoryString("Type"), pdf::PDFObject::createName("Font"));
    font.addEntry(pdf::PDFInplaceOrMemoryString("Subtype"), pdf::PDFObject::createName("Type1"));
    font.addEntry(pdf::PDFInplaceOrMemoryString("BaseFont"), pdf::PDFObject::createName("Helvetica"));
    font.addEntry(pdf::PDFInplaceOrMemoryString("Encoding"), pdf::PDFObject::createName("WinAnsiEncoding"));
    pdf::PDFObjectReference fontRef = builder.addObject(pdf::PDFObject::createDictionary(std::move(font)));

    pdf::PDFDictionaryBuilder fonts;
    fonts.addEntry(pdf::PDFInplaceOrMemoryString("F1"), pdf::PDFObject::createReference(fontRef));
    pdf::PDFDictionaryBuilder resources;
    resources.addEntry(pdf::PDFInplaceOrMemoryString("Font"), pdf::PDFObject::createDictionary(std::move(fonts)));

    pdf::PDFDictionaryBuilder pageUpdate;
    pageUpdate.addEntry(pdf::PDFInplaceOrMemoryString("Resources"), pdf::PDFObject::createDictionary(std::move(resources)));
    pageUpdate.addEntry(pdf::PDFInplaceOrMemoryString("Contents"), pdf::PDFObject::createReference(contentRef));
    builder.mergeTo(pageRef, pdf::PDFObject::createDictionary(std::move(pageUpdate)));

    builder.createAnnotationRedact(pageRef, QRectF(10, 140, 180, 40), Qt::black, Qt::red);

    return builder.build();
}

pdf::PDFDocument RedactTest::redact(const pdf::PDFDocument* document, QColor fillColor)
{
    pdf::PDFCMSGeneric cms;
    pdf::PDFFontCache fontCache(32, 32);
    pdf::PDFICCProfileCache iccProfileCache;
    pdf::PDFOptionalContentActivity activity(document, pdf::OCUsage::View, nullptr);
    pdf::PDFMeshQualitySettings meshQualitySettings;
    fontCache.setDocument(pdf::PDFModifiedDocument(const_cast<pdf::PDFDocument*>(document), &activity));
    iccProfileCache.setDocument(pdf::PDFModifiedDocument(const_cast<pdf::PDFDocument*>(document), &activity));

    pdf::PDFRedact redactProcessor(document, &fontCache, &iccProfileCache, &cms, &activity, &meshQualitySettings, fillColor);
    return redactProcessor.perform(pdf::PDFRedact::None);
}

QImage RedactTest::renderPage(const pdf::PDFDocument* document)
{
    pdf::PDFCMSGeneric cms;
    pdf::PDFFontCache fontCache(32, 32);
    pdf::PDFICCProfileCache iccProfileCache;
    pdf::PDFOptionalContentActivity activity(document, pdf::OCUsage::View, nullptr);
    fontCache.setDocument(pdf::PDFModifiedDocument(const_cast<pdf::PDFDocument*>(document), &activity));
    iccProfileCache.setDocument(pdf::PDFModifiedDocument(const_cast<pdf::PDFDocument*>(document), &activity));

    pdf::PDFRenderer renderer(document, &fontCache, &iccProfileCache, &cms, &activity,
                              pdf::PDFRenderer::Features(), pdf::PDFMeshQualitySettings());

    QImage image(200, 200, QImage::Format_RGB888);
    image.fill(Qt::white);

    QPainter painter(&image);
    renderer.render(&painter, QRectF(0, 0, image.width(), image.height()), 0);
    painter.end();
    return image;
}

int RedactTest::getDarkPixelCount(const QImage& image, QRect rect)
{
    int count = 0;
    for (int y = rect.top(); y <= rect.bottom(); ++y)
    {
        for (int x = rect.left(); x <= rect.right(); ++x)
        {
            if (qGray(image.pixel(x, y)) < 128)
            {
                ++count;
            }
        }
    }
    return count;
}

bool RedactTest::containsInDecodedStreams(const pdf::PDFDocument* document, const QByteArray& text)
{
    for (const pdf::PDFObjectStorage::Entry& entry : document->getStorage().getObjects())
    {
        if (entry.object.isStream() && document->getDecodedStream(entry.object.getStream()).contains(text))
        {
            return true;
        }
    }
    return false;
}

void RedactTest::redactedTextIsRemoved()
{
    pdf::PDFDocument document = createDocument();
    QVERIFY(containsInDecodedStreams(&document, "(SECRET)"));

    // Without fill color, the redacted area must be blank: the glyphs are cut away, not covered
    const QImage originalImage = renderPage(&document);
    QVERIFY(getDarkPixelCount(originalImage, SECRET_AREA) > 50);
    QVERIFY(getDarkPixelCount(originalImage, PUBLIC_AREA) > 50);

    pdf::PDFDocument redactedDocument = redact(&document, QColor());
    QCOMPARE(redactedDocument.getCatalog()->getPageCount(), size_t(1));
    QVERIFY(redactedDocument.getCatalog()->getPage(0)->getAnnotations().empty());
    QVERIFY(!containsInDecodedStreams(&redactedDocument, "SECRET"));

    const QImage redactedImage = renderPage(&redactedDocument);
    QCOMPARE(getDarkPixelCount(redactedImage, SECRET_AREA), 0);
    QCOMPARE(getDarkPixelCount(redactedImage, PUBLIC_AREA), getDarkPixelCount(originalImage, PUBLIC_AREA));
}

void RedactTest::redactedAreaIsFilledWithTheColor()
{
    pdf::PDFDocument document = createDocument();
    pdf::PDFDocument redactedDocument = redact(&document, Qt::black);

    const QImage redactedImage = renderPage(&redactedDocument);
    QCOMPARE(getDarkPixelCount(redactedImage, SECRET_AREA), SECRET_AREA.width() * SECRET_AREA.height());
    QVERIFY(getDarkPixelCount(redactedImage, PUBLIC_AREA) > 50);
    QVERIFY(getDarkPixelCount(redactedImage, PUBLIC_AREA) < PUBLIC_AREA.width() * PUBLIC_AREA.height() / 2);
}

QTEST_GUILESS_MAIN(RedactTest)

#include "tst_redacttest.moc"
