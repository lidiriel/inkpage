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

#include "pdfocrexternaltextlayer.h"
#include "pdfocrtextlayerwriter.h"
#include "pdfdocument.h"
#include "pdfdocumentbuilder.h"
#include "pdfobjectutils.h"
#include "pdfparser.h"
#include "pdfstreamfilters.h"
#include "pdfexception.h"

#include <algorithm>
#include <map>
#include <set>

#include "pdfdbgheap.h"

namespace pdf
{

/// Scanner of a content stream for the invisible text
class PDFOCRExternalTextLayerScanner
{
public:
    struct TextObject
    {
        PDFInteger begin = 0;   ///< Position of the operator BT
        PDFInteger end = 0;     ///< Position after the operator ET
    };

    /// Scans the content. Returns false for a damaged content (it must not be changed).
    bool scan(const QByteArray& content);

    /// Text objects showing only invisible text, outside of an optional content
    std::vector<TextObject> invisibleTextObjects;

    bool hasInvisibleText = false;  ///< Some text is shown with the rendering mode 3
    bool hasVisibleOutput = false;  ///< Something else is painted (paths, images, shadings, forms, visible text)

private:
    static bool isShowTextOperator(const QByteArray& command)
    {
        return command == "Tj" || command == "TJ" || command == "'" || command == "\"";
    }

    static bool isPaintingOperator(const QByteArray& command)
    {
        static const std::set<QByteArray> operators = { "S", "s", "f", "F", "f*", "B", "B*", "b", "b*", "sh", "Do", "BI", "d0", "d1" };
        return operators.count(command) > 0;
    }
};

bool PDFOCRExternalTextLayerScanner::scan(const QByteArray& content)
{
    invisibleTextObjects.clear();
    hasInvisibleText = false;
    hasVisibleOutput = false;

    // Text rendering mode is a part of the graphic state (q/Q), the marked content
    // sequences are tracked to know, whether the text is already in an optional content
    int renderingMode = 0;
    std::vector<int> savedRenderingModes;
    std::vector<bool> markedContents;
    int optionalContentDepth = 0;

    bool isInTextObject = false;
    bool hasTextShown = false;
    bool isOnlyInvisible = true;
    TextObject textObject;

    std::vector<PDFLexicalAnalyzer::Token> operands;

    try
    {
        PDFLexicalAnalyzer analyzer(content.constBegin(), content.constEnd());
        while (true)
        {
            analyzer.skipWhitespaceAndComments();
            const PDFInteger tokenBegin = analyzer.pos();
            const PDFLexicalAnalyzer::Token token = analyzer.fetch();
            if (token.type == PDFLexicalAnalyzer::TokenType::EndOfFile)
            {
                break;
            }

            if (token.type != PDFLexicalAnalyzer::TokenType::Command)
            {
                operands.push_back(token);
                continue;
            }

            const QByteArray command = token.data.toByteArray();
            if (command == "q")
            {
                savedRenderingModes.push_back(renderingMode);
            }
            else if (command == "Q")
            {
                if (!savedRenderingModes.empty())
                {
                    renderingMode = savedRenderingModes.back();
                    savedRenderingModes.pop_back();
                }
            }
            else if (command == "Tr")
            {
                if (!operands.empty() && (operands.back().type == PDFLexicalAnalyzer::TokenType::Integer || operands.back().type == PDFLexicalAnalyzer::TokenType::Real))
                {
                    renderingMode = qRound(operands.back().data.toDouble());
                }
            }
            else if (command == "BT")
            {
                if (isInTextObject)
                {
                    return false;
                }
                isInTextObject = true;
                hasTextShown = false;
                isOnlyInvisible = true;
                textObject.begin = tokenBegin;
            }
            else if (command == "ET")
            {
                if (!isInTextObject)
                {
                    return false;
                }
                isInTextObject = false;
                textObject.end = analyzer.pos();
                if (hasTextShown && isOnlyInvisible && optionalContentDepth == 0)
                {
                    invisibleTextObjects.push_back(textObject);
                }
            }
            else if (isShowTextOperator(command))
            {
                hasTextShown = true;
                if (renderingMode == 3)
                {
                    hasInvisibleText = true;
                }
                else
                {
                    isOnlyInvisible = false;
                    hasVisibleOutput = true;
                }
            }
            else if (command == "BMC")
            {
                markedContents.push_back(false);
            }
            else if (command == "BDC")
            {
                const bool isOptionalContent = operands.size() >= 2 &&
                                               operands[operands.size() - 2].type == PDFLexicalAnalyzer::TokenType::Name &&
                                               operands[operands.size() - 2].data.toByteArray() == "OC";
                markedContents.push_back(isOptionalContent);
                if (isOptionalContent)
                {
                    ++optionalContentDepth;
                }
            }
            else if (command == "EMC")
            {
                if (markedContents.empty())
                {
                    return false;
                }
                if (markedContents.back())
                {
                    --optionalContentDepth;
                }
                markedContents.pop_back();
            }
            else if (isPaintingOperator(command))
            {
                hasVisibleOutput = true;
                if (command == "BI")
                {
                    // Inline image data are not tokens: skip to the end of the image
                    const PDFInteger endPosition = analyzer.findSubstring("EI", analyzer.pos());
                    if (endPosition == -1)
                    {
                        return false;
                    }
                    analyzer.seek(endPosition + 2);
                }
            }

            operands.clear();
        }
    }
    catch (const PDFException&)
    {
        return false;
    }

    // An unclosed text object is not enclosed (it can continue in the next stream)
    return true;
}

int PDFOCRExternalTextLayer::Report::getFormCount() const
{
    int count = 0;
    for (const PageReport& page : pages)
    {
        count += page.formCount;
    }
    return count;
}

int PDFOCRExternalTextLayer::Report::getTextObjectCount() const
{
    int count = 0;
    for (const PageReport& page : pages)
    {
        count += page.textObjectCount;
    }
    return count;
}

bool PDFOCRExternalTextLayer::isInvisibleTextContent(const QByteArray& content)
{
    PDFOCRExternalTextLayerScanner scanner;
    return scanner.scan(content) && scanner.hasInvisibleText && !scanner.hasVisibleOutput;
}

QByteArray PDFOCRExternalTextLayer::encloseInvisibleTextObjects(const QByteArray& content, const QByteArray& propertiesKey, int* count)
{
    *count = 0;

    PDFOCRExternalTextLayerScanner scanner;
    if (!scanner.scan(content) || scanner.invisibleTextObjects.empty())
    {
        return content;
    }

    const QByteArray begin = "/OC /" + propertiesKey + " BDC\n";
    const QByteArray end = "\nEMC\n";

    QByteArray result;
    result.reserve(content.size() + qsizetype(scanner.invisibleTextObjects.size()) * (begin.size() + end.size()));
    PDFInteger position = 0;
    for (const PDFOCRExternalTextLayerScanner::TextObject& textObject : scanner.invisibleTextObjects)
    {
        result.append(content.constData() + position, textObject.begin - position);
        result.append(begin);
        result.append(content.constData() + textObject.begin, textObject.end - textObject.begin);
        result.append(end);
        position = textObject.end;
    }
    result.append(content.constData() + position, content.size() - position);

    *count = int(scanner.invisibleTextObjects.size());
    return result;
}

/// Implementation shared by the analysis and the application
class PDFOCRExternalTextLayerImpl
{
public:
    static PDFOCRExternalTextLayer::Report process(PDFDocumentBuilder* builder, const PDFDocument* document);
};

PDFOCRExternalTextLayer::Report PDFOCRExternalTextLayer::analyze(const PDFDocument* document)
{
    return PDFOCRExternalTextLayerImpl::process(nullptr, document);
}

PDFOCRExternalTextLayer::Report PDFOCRExternalTextLayer::apply(PDFDocumentBuilder* builder, const PDFDocument* document)
{
    return PDFOCRExternalTextLayerImpl::process(builder, document);
}

PDFOCRExternalTextLayer::Report PDFOCRExternalTextLayerImpl::process(PDFDocumentBuilder* builder, const PDFDocument* document)
{
    PDFOCRExternalTextLayer::Report report;
    if (!document)
    {
        return report;
    }

    const PDFCatalog* catalog = document->getCatalog();
    const PDFObjectStorage& storage = document->getStorage();
    const QString optionalContentName = QString::fromLatin1(PDFOCRTextLayerWriter::OPTIONAL_CONTENT_NAME);
    PDFObjectReference optionalContentGroup = builder ? builder->findOptionalContentGroup(optionalContentName) : PDFObjectReference();

    auto getOptionalContentGroup = [&]()
    {
        if (!optionalContentGroup.isValid())
        {
            // At the bottom of the list of the layers, as the layer of the text layer writer
            optionalContentGroup = builder->createOptionalContentGroup(optionalContentName, true, true, false);
        }
        return optionalContentGroup;
    };

    // Forms are shared by the pages: each one is checked and marked once
    std::map<PDFObjectReference, bool> checkedForms;
    std::set<PDFObjectReference> markedForms;

    for (size_t i = 0; i < catalog->getPageCount(); ++i)
    {
        const PDFInteger pageIndex = PDFInteger(i);
        const PDFPage* page = catalog->getPage(i);
        PDFOCRExternalTextLayer::PageReport pageReport;
        pageReport.pageIndex = pageIndex;

        // Forms of the page drawing only invisible text, without an optional content
        std::vector<PDFObjectReference> pageForms;
        const PDFDictionary* resources = document->getDictionaryFromObject(page->getResources());
        const PDFDictionary* xobjects = resources ? document->getDictionaryFromObject(resources->get("XObject")) : nullptr;
        for (size_t j = 0; xobjects && j < xobjects->getCount(); ++j)
        {
            const PDFObject& value = xobjects->getValue(j);
            if (!value.isReference())
            {
                continue;
            }

            const PDFObjectReference reference = value.getReference();
            auto it = checkedForms.find(reference);
            if (it == checkedForms.end())
            {
                bool isInvisibleTextForm = false;
                const PDFObject& formObject = storage.getObject(reference);
                if (formObject.isStream())
                {
                    const PDFStream* stream = formObject.getStream();
                    const PDFDictionary* dictionary = stream->getDictionary();
                    const PDFObject& subtype = document->getObject(dictionary->get("Subtype"));
                    if (subtype.isName() && subtype.getString() == "Form" && !dictionary->hasKey("OC"))
                    {
                        isInvisibleTextForm = PDFOCRExternalTextLayer::isInvisibleTextContent(document->getDecodedStream(stream));
                    }
                }
                it = checkedForms.emplace(reference, isInvisibleTextForm).first;
            }

            if (it->second)
            {
                pageForms.push_back(reference);
            }
        }
        pageReport.formCount = int(pageForms.size());

        // Text objects of the page content (the own text layer of inkpage is excluded)
        const std::vector<PDFObjectReference> ownContent = PDFOCRTextLayerWriter::getOwnLayerContentReferences(document, pageIndex);
        std::vector<PDFObjectReference> contentReferences = PDFOCRTextLayerWriter::getPageContentReferences(document, pageIndex);

        // Key of the layer in the properties of the page (a key used by another object is not taken)
        PDFDictionaryBuilder properties = resources ? PDFObjectUtils::copyDictionary(&storage, resources->get("Properties")) : PDFDictionaryBuilder();
        QByteArray propertiesKey = PDFOCRTextLayerWriter::PROPERTIES_RESOURCE_PREFIX;
        int suffix = 1;
        while (properties.hasKey(propertiesKey))
        {
            const PDFObject& value = properties.get(propertiesKey);
            if (optionalContentGroup.isValid() && value.isReference() && value.getReference() == optionalContentGroup)
            {
                break;
            }
            propertiesKey = QByteArray(PDFOCRTextLayerWriter::PROPERTIES_RESOURCE_PREFIX) + "_" + QByteArray::number(suffix++);
        }

        std::map<PDFObjectReference, QByteArray> changedContents;
        for (const PDFObjectReference& reference : contentReferences)
        {
            if (std::find(ownContent.cbegin(), ownContent.cend(), reference) != ownContent.cend() || changedContents.count(reference))
            {
                continue;
            }

            const PDFObject& contentObject = storage.getObject(reference);
            if (!contentObject.isStream())
            {
                continue;
            }

            int count = 0;
            QByteArray content = PDFOCRExternalTextLayer::encloseInvisibleTextObjects(document->getDecodedStream(contentObject.getStream()), propertiesKey, &count);
            if (count > 0)
            {
                pageReport.textObjectCount += count;
                changedContents[reference] = std::move(content);
            }
        }

        if (pageReport.formCount == 0 && pageReport.textObjectCount == 0)
        {
            continue;
        }
        report.pages.push_back(pageReport);

        if (!builder)
        {
            continue;
        }

        // Forms: the optional content entry, the content is not changed
        for (const PDFObjectReference& reference : pageForms)
        {
            if (!markedForms.insert(reference).second)
            {
                continue;
            }

            const PDFStream* stream = builder->getObjectByReference(reference).getStream();
            PDFDictionaryBuilder dictionary(*stream->getDictionary());
            dictionary.setEntry(PDFInplaceOrMemoryString("OC"), PDFObject::createReference(getOptionalContentGroup()));
            QByteArray data = *stream->getContent();
            builder->setObject(reference, PDFObject::createStream(PDFStream(std::move(dictionary), std::move(data))));
        }

        // Page content: new streams for this page (a stream can be shared by other pages,
        // whose properties do not know the key of the layer)
        if (!changedContents.empty())
        {
            PDFArrayBuilder contents;
            for (const PDFObjectReference& reference : contentReferences)
            {
                auto it = changedContents.find(reference);
                if (it == changedContents.end())
                {
                    contents.appendItem(PDFObject::createReference(reference));
                    continue;
                }

                PDFDictionaryBuilder streamDictionary;
                const QByteArray compressed = PDFFlateDecodeFilter::compress(it->second);
                streamDictionary.setEntry(PDFInplaceOrMemoryString("Filter"), PDFObject::createName("FlateDecode"));
                streamDictionary.setEntry(PDFInplaceOrMemoryString("Length"), PDFObject::createInteger(compressed.size()));
                QByteArray streamData = compressed;
                const PDFObjectReference newReference = builder->addObject(PDFObject::createStream(PDFStream(std::move(streamDictionary), std::move(streamData))));
                contents.appendItem(PDFObject::createReference(newReference));
            }

            PDFDictionaryBuilder pageResources = PDFObjectUtils::copyDictionary(builder->getStorage(), page->getResources());
            PDFDictionaryBuilder pageProperties = PDFObjectUtils::copyDictionary(builder->getStorage(), pageResources.get("Properties"));
            pageProperties.setEntry(PDFInplaceOrMemoryString(propertiesKey), PDFObject::createReference(getOptionalContentGroup()));
            pageResources.setEntry(PDFInplaceOrMemoryString("Properties"), PDFObject::createDictionary(std::move(pageProperties)));

            const PDFObjectReference pageReference = page->getPageReference();
            PDFDictionaryBuilder pageDictionary = PDFObjectUtils::copyDictionary(builder->getStorage(), builder->getObjectByReference(pageReference));
            pageDictionary.setEntry(PDFInplaceOrMemoryString("Contents"), PDFObject::createArray(std::move(contents)));
            pageDictionary.setEntry(PDFInplaceOrMemoryString("Resources"), PDFObject::createDictionary(std::move(pageResources)));
            builder->setObject(pageReference, PDFObject::createDictionary(std::move(pageDictionary)));
        }
    }

    return report;
}

}   // namespace pdf
