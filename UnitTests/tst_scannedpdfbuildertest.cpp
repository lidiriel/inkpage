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

#include "scannedpdfbuilder.h"

#include "pdfdocumentbuilder.h"

#include <QtTest>
#include <QImage>

/// Tests of the pages made from the scanned images (Scanner plugin). The
/// builder does not need SANE, so it is tested even without a scanner.
class ScannedPdfBuilderTest : public QObject
{
    Q_OBJECT

private slots:
    void pageSizeComesFromTheResolution();
    void pagesAreAppendedToAnExistingDocument();
    void camerasAreListedAfterScanners();

private:
    static QImage createImage(int width, int height);
    static int getImageXObjectCount(const pdf::PDFDocument& document);
};

QImage ScannedPdfBuilderTest::createImage(int width, int height)
{
    QImage image(width, height, QImage::Format_RGB888);
    image.fill(Qt::white);
    return image;
}

int ScannedPdfBuilderTest::getImageXObjectCount(const pdf::PDFDocument& document)
{
    int count = 0;
    for (const pdf::PDFObjectStorage::Entry& entry : document.getStorage().getObjects())
    {
        if (entry.object.isStream())
        {
            const pdf::PDFDictionary* dictionary = entry.object.getStream()->getDictionary();
            const pdf::PDFObject& subtype = document.getObject(dictionary->get("Subtype"));
            if (subtype.isName() && subtype.getString() == "Image")
            {
                ++count;
            }
        }
    }
    return count;
}

void ScannedPdfBuilderTest::pageSizeComesFromTheResolution()
{
    std::vector<pdfplugin::ScannedPage> pages(4);

    // A4 at 300 DPI: 2480 x 3508 pixels make 595.2 x 842 points (smaller image to keep the test fast)
    pages[0].image = createImage(300, 600);
    pages[0].dpiX = 300;
    pages[0].dpiY = 300;

    // Different horizontal and vertical resolutions
    pages[1].image = createImage(150, 150);
    pages[1].dpiX = 150;
    pages[1].dpiY = 75;

    // An empty image makes no page
    pages[2].dpiX = 300;

    // Unknown resolution: 300 DPI
    pages[3].image = createImage(600, 300);
    pages[3].dpiX = 0;
    pages[3].dpiY = 0;

    pdf::PDFDocumentBuilder builder;
    pdfplugin::ScannedPdfBuilder::appendPages(&builder, pages);
    pdf::PDFDocument document = builder.build();

    QCOMPARE(document.getCatalog()->getPageCount(), size_t(3));
    QCOMPARE(document.getCatalog()->getPage(0)->getMediaBox(), QRectF(0, 0, 72, 144));
    QCOMPARE(document.getCatalog()->getPage(1)->getMediaBox(), QRectF(0, 0, 72, 144));
    QCOMPARE(document.getCatalog()->getPage(2)->getMediaBox(), QRectF(0, 0, 144, 72));
    QCOMPARE(getImageXObjectCount(document), 3);
}

void ScannedPdfBuilderTest::pagesAreAppendedToAnExistingDocument()
{
    pdf::PDFDocumentBuilder builder;
    builder.appendPage(QRectF(0, 0, 595, 842));
    pdf::PDFDocument document = builder.build();

    std::vector<pdfplugin::ScannedPage> pages(1);
    pages[0].image = createImage(300, 300);

    pdf::PDFDocumentModifier modifier(&document);
    pdfplugin::ScannedPdfBuilder::appendPages(modifier.getBuilder(), pages);
    modifier.markReset();
    QVERIFY(modifier.finalize());

    pdf::PDFDocumentPointer modifiedDocument = modifier.getDocument();
    QCOMPARE(modifiedDocument->getCatalog()->getPageCount(), size_t(2));
    QCOMPARE(modifiedDocument->getCatalog()->getPage(0)->getMediaBox(), QRectF(0, 0, 595, 842));
    QCOMPARE(modifiedDocument->getCatalog()->getPage(1)->getMediaBox(), QRectF(0, 0, 72, 72));
}

void ScannedPdfBuilderTest::camerasAreListedAfterScanners()
{
    // The order of "scanimage -L" with a webcam and a network scanner
    auto device = [](const char* id, const char* type)
    {
        pdfplugin::ScannerDevice result;
        result.id = QString::fromLatin1(id);
        result.type = QString::fromLatin1(type);
        return result;
    };
    std::vector<pdfplugin::ScannerDevice> devices = { device("v4l:/dev/video0", "virtual device"),
                                                      device("escl:https://192.168.1.71:443", "flatbed scanner"),
                                                      device("webcam:0", "Video camera"),
                                                      device("airscan:e0:Printer", "eSCL network scanner") };
    pdfplugin::sortScannerDevices(devices);

    QStringList ids;
    for (const pdfplugin::ScannerDevice& sortedDevice : devices)
    {
        ids << sortedDevice.id;
    }
    QCOMPARE(ids, QStringList({ "escl:https://192.168.1.71:443", "airscan:e0:Printer", "v4l:/dev/video0", "webcam:0" }));
}

QTEST_MAIN(ScannedPdfBuilderTest)

#include "tst_scannedpdfbuildertest.moc"
