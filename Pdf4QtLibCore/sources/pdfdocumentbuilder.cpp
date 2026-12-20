// MIT License
//
// Copyright (c) 2018-2026 Jakub Melka and Contributors
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#include "pdfdocumentbuilder.h"
#include "pdfencoding.h"
#include "pdfconstants.h"
#include "pdfdocumentreader.h"
#include "pdfobjectutils.h"
#include "pdfnametreeloader.h"
#include "pdfparser.h"
#include "pdfstreamfilters.h"
#include "pdfannotationmanipulator.h"

#include <QBuffer>
#include <QTextBoundaryFinder>
#include <QFontMetricsF>
#include <QPainter>
#include <QPdfWriter>

#include <cmath>
#include <set>

namespace pdf
{

PDFObjectReference PDFDocumentBuilder::createSignatureField(QString fieldName,
                                                            PDFObjectReference signatureValue,
                                                            PDFObjectReference page,
                                                            PDFObjectReference appearanceStream,
                                                            QRectF rect)
{
    // The generated widget helpers concatenate direct arrays. Resolve /Annots
    // first so that an existing indirect array is not replaced by the new widget.
    const PDFDictionary* pageDictionary = m_storage.getDictionaryFromObject(m_storage.getObjectByReference(page));
    if (pageDictionary && pageDictionary->get("Annots").isReference())
    {
        PDFObjectFactory annotations;
        annotations.beginDictionary();
        annotations.beginDictionaryItem("Annots");
        annotations << m_storage.getObject(pageDictionary->get("Annots"));
        annotations.endDictionaryItem();
        annotations.endDictionary();
        mergeTo(page, annotations.takeObject());
    }

    const PDFObjectReference field = createFormFieldSignature(fieldName, {}, signatureValue);
    if (m_storage.getObjectByReference(appearanceStream).isStream() && !rect.isEmpty())
    {
        createFormFieldWidget(field, page, appearanceStream, rect);
    }
    else
    {
        createInvisibleFormFieldWidget(field, page);
    }

    PDFObjectFactory factory;
    factory.beginDictionary();
    factory.beginDictionaryItem("F");
    factory << PDFInteger(PDFAnnotation::Print);
    factory.endDictionaryItem();
    factory.endDictionary();
    mergeTo(field, factory.takeObject());

    const PDFDictionary* catalog = m_storage.getDictionaryFromObject(m_storage.getObjectByReference(getCatalogReference()));
    const PDFObject acroFormObject = catalog->get("AcroForm");
    const PDFDictionary* existingForm = m_storage.getDictionaryFromObject(acroFormObject);
    PDFDictionaryBuilder form = existingForm ? PDFDictionaryBuilder(*existingForm) : PDFDictionaryBuilder();
    const PDFObject fieldsObject = m_storage.getObject(form.get("Fields"));
    PDFArrayBuilder fields = fieldsObject.isArray() ? PDFArrayBuilder(*fieldsObject.getArray()) : PDFArrayBuilder();
    fields.appendItem(PDFObject::createReference(field));
    form.setEntry(PDFInplaceOrMemoryString("Fields"), PDFObject::createArray(std::move(fields)));

    const PDFObject flags = m_storage.getObject(form.get("SigFlags"));
    form.setEntry(PDFInplaceOrMemoryString("SigFlags"), PDFObject::createInteger((flags.isInt() ? flags.getInteger() : 0) | 3));
    if (!existingForm)
    {
        form.setEntry(PDFInplaceOrMemoryString("NeedAppearances"), PDFObject::createBool(false));
    }

    PDFObject updatedForm = PDFObject::createDictionary(std::move(form));
    if (existingForm && acroFormObject.isReference())
    {
        setObject(acroFormObject.getReference(), std::move(updatedForm));
    }
    else
    {
        setCatalogAcroForm(addObject(std::move(updatedForm)));
    }
    return field;
}

QByteArray PDFDocumentBuilder::formatPDFReal(PDFReal value)
{
    QByteArray text = QByteArray::number(value, 'f', 6);

    while (text.endsWith('0'))
    {
        text.chop(1);
    }

    if (text.endsWith('.'))
    {
        text.chop(1);
    }

    if (text.isEmpty() || text == "-0")
    {
        text = "0";
    }

    return text;
}

void PDFDocumentBuilder::appendPDFPoint(QByteArray& data, const QPointF& point)
{
    data.append(formatPDFReal(point.x()));
    data.append(' ');
    data.append(formatPDFReal(point.y()));
}

QColor PDFDocumentBuilder::getAnnotationDrawColor(const std::vector<PDFReal>& color, PDFReal opacity)
{
    switch (color.size())
    {
        case 1:
        {
            const PDFReal gray = color.front();
            return QColor::fromRgbF(gray, gray, gray, opacity);
        }

        case 3:
        {
            return QColor::fromRgbF(color[0], color[1], color[2], opacity);
        }

        case 4:
        {
            return QColor::fromCmykF(color[0], color[1], color[2], color[3], opacity);
        }

        default:
            break;
    }

    QColor black(Qt::black);
    black.setAlphaF(opacity);
    return black;
}

QByteArray PDFDocumentBuilder::getBlendModeNameForAppearance(BlendMode blendMode)
{
    const QString blendModeName = PDFBlendModeInfo::getBlendModeName(blendMode);
    if (blendModeName.isEmpty() || blendModeName == "Unknown")
    {
        return "Multiply";
    }

    return blendModeName.toLatin1();
}

void PDFDocumentBuilder::appendHighlightQuadrilateralPath(QByteArray& data, const PDFAnnotationQuadrilaterals::Quadrilateral& quadrilateral)
{
    appendPDFPoint(data, quadrilateral[0]);
    data.append(" m ");
    appendPDFPoint(data, quadrilateral[1]);
    data.append(" l ");
    appendPDFPoint(data, quadrilateral[3]);
    data.append(" l ");
    appendPDFPoint(data, quadrilateral[2]);
    data.append(" l h f\n");
}

PDFFreeTextStyle PDFDocumentBuilder::createDefaultFreeTextStyle(TextAlignment alignment) const
{
    PDFFreeTextStyle style;
    style.textAlignment = alignment;
    return style;
}

QByteArray PDFDocumentBuilder::normalizeFreeTextFontName(QString fontName)
{
    fontName = fontName.simplified();
    if (fontName.isEmpty())
    {
        return "Helvetica";
    }

    const QByteArray utf8 = fontName.toUtf8();
    QByteArray result;
    result.reserve(utf8.size() * 3);

    for (const unsigned char c : utf8)
    {
        const bool allowed = (c >= 'a' && c <= 'z') ||
                             (c >= 'A' && c <= 'Z') ||
                             (c >= '0' && c <= '9') ||
                             c == '-' ||
                             c == '_';
        if (allowed)
        {
            result.append(char(c));
        }
        else
        {
            result.append('#');
            const char* hex = "0123456789ABCDEF";
            result.append(hex[(c >> 4) & 0x0F]);
            result.append(hex[c & 0x0F]);
        }
    }

    return result.isEmpty() ? QByteArray("Helvetica") : result;
}

QString PDFDocumentBuilder::createVerticalFreeText(const QString& text)
{
    // A letter can be made of several characters (a letter and its accent)
    const QString line = removeVerticalFreeTextBreaks(text);
    QStringList letters;
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, line);
    qsizetype start = 0;
    while (finder.toNextBoundary() != -1)
    {
        letters << line.mid(start, finder.position() - start);
        start = finder.position();
    }
    return letters.join(QLatin1Char('\n'));
}

QString PDFDocumentBuilder::removeVerticalFreeTextBreaks(const QString& text)
{
    QString line = text;
    line.remove(QLatin1Char('\r'));
    line.remove(QLatin1Char('\n'));
    return line;
}

QString PDFDocumentBuilder::decodeFreeTextFontName(QByteArray fontName)
{
    if (fontName.startsWith('/'))
    {
        fontName.remove(0, 1);
    }

    QByteArray decoded;
    decoded.reserve(fontName.size());

    auto fromHex = [](char c) -> int
    {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };

    for (int i = 0; i < fontName.size(); ++i)
    {
        if (fontName[i] == '#' && i + 2 < fontName.size())
        {
            const int h1 = fromHex(fontName[i + 1]);
            const int h2 = fromHex(fontName[i + 2]);
            if (h1 >= 0 && h2 >= 0)
            {
                decoded.append(char((h1 << 4) | h2));
                i += 2;
                continue;
            }
        }

        decoded.append(fontName[i]);
    }

    const QString result = QString::fromUtf8(decoded);
    return result.isEmpty() ? QStringLiteral("Helvetica") : result;
}

QByteArray PDFDocumentBuilder::createFreeTextDefaultAppearance(const PDFFreeTextStyle& style)
{
    const QByteArray fontName = normalizeFreeTextFontName(style.fontFamily);
    const PDFReal fontSize = qMax(style.fontSize, PDFReal(1.0));

    QByteArray defaultAppearance;
    defaultAppearance.append('/');
    defaultAppearance.append(fontName);
    defaultAppearance.append(' ');
    defaultAppearance.append(QByteArray::number(fontSize, 'f', 3));
    defaultAppearance.append(" Tf ");

    const QColor color = style.textColor.isValid() ? style.textColor : QColor(Qt::black);
    defaultAppearance.append(QByteArray::number(color.redF(), 'f', 6));
    defaultAppearance.append(' ');
    defaultAppearance.append(QByteArray::number(color.greenF(), 'f', 6));
    defaultAppearance.append(' ');
    defaultAppearance.append(QByteArray::number(color.blueF(), 'f', 6));
    defaultAppearance.append(" rg");

    return defaultAppearance;
}

QRectF PDFDocumentBuilder::resizeFreeTextRectangleToContents(QRectF rectangle,
                                                              const QString& contents,
                                                              const PDFFreeTextStyle& style,
                                                              PDFReal padding) const
{
    rectangle = rectangle.normalized();
    if (!rectangle.isValid())
    {
        return rectangle;
    }

    const QString text = contents.isEmpty() ? QStringLiteral(" ") : contents;

    QFont font(style.fontFamily);
    font.setPixelSize(qMax(int(std::ceil(style.fontSize)), 1));
    QFontMetricsF metrics(font);

    PDFReal maxLineWidth = 0.0;
    const QStringList lines = text.split('\n');
    for (const QString& line : lines)
    {
        maxLineWidth = qMax(maxLineWidth, metrics.horizontalAdvance(line.isEmpty() ? QStringLiteral(" ") : line));
    }

    const PDFReal paddedWidth = qMax<PDFReal>(rectangle.width(), maxLineWidth + 2.0 * padding);
    const PDFReal wrappedWidth = qMax<PDFReal>(paddedWidth - 2.0 * padding, 1.0);
    const QRectF constrainedRect(0.0, 0.0, wrappedWidth, 1000000.0);
    const QRectF textRect = metrics.boundingRect(constrainedRect, int(Qt::TextWordWrap | Qt::AlignLeft | Qt::AlignTop), text);
    const PDFReal paddedHeight = qMax<PDFReal>(rectangle.height(), textRect.height() + 2.0 * padding);

    rectangle.setSize(QSizeF(paddedWidth, paddedHeight));
    return rectangle;
}

PDFAnnotationDefaultAppearance PDFDocumentBuilder::getDefaultFreeTextAppearance(const PDFDictionary* dictionary)
{
    if (!dictionary)
    {
        return PDFAnnotationDefaultAppearance();
    }

    QByteArray appearanceString;
    const PDFObject& appearanceObject = dictionary->get("DA");
    if (appearanceObject.isString())
    {
        appearanceString = appearanceObject.getString();
    }

    return PDFAnnotationDefaultAppearance::parse(appearanceString);
}

QColor PDFDocumentBuilder::readColorFromPDFObject(const PDFObjectStorage* storage, PDFObject object, QColor defaultColor)
{
    if (object.isArray())
    {
        const PDFArray* array = object.getArray();
        std::vector<PDFReal> components;
        components.reserve(array->getCount());
        for (size_t i = 0; i < array->getCount(); ++i)
        {
            const PDFObject& item = array->getItem(i);
            if (item.isReal())
            {
                components.push_back(item.getReal());
            }
            else if (item.isInt())
            {
                components.push_back(item.getInteger());
            }
            else
            {
                return defaultColor;
            }
        }

        if (components.size() == 3)
        {
            return QColor::fromRgbF(qBound(0.0, components[0], 1.0),
                                    qBound(0.0, components[1], 1.0),
                                    qBound(0.0, components[2], 1.0));
        }
        if (components.size() == 1)
        {
            const PDFReal gray = qBound(0.0, components[0], 1.0);
            return QColor::fromRgbF(gray, gray, gray);
        }
    }

    if (storage)
    {
        PDFDocumentDataLoaderDecorator loader(storage);
        const std::vector<PDFReal> components = loader.readNumberArray(object, { });
        if (components.size() == 3)
        {
            return QColor::fromRgbF(qBound(0.0, components[0], 1.0),
                                    qBound(0.0, components[1], 1.0),
                                    qBound(0.0, components[2], 1.0));
        }
        if (components.size() == 1)
        {
            const PDFReal gray = qBound(0.0, components[0], 1.0);
            return QColor::fromRgbF(gray, gray, gray);
        }
    }

    return defaultColor;
}

PDFObject PDFDocumentBuilder::createPDFColor(const QColor& color)
{
    const QColor effectiveColor = color.isValid() ? color : QColor(Qt::black);
    PDFObjectFactory factory;
    factory << std::initializer_list<PDFReal>{ effectiveColor.redF(), effectiveColor.greenF(), effectiveColor.blueF() };
    return factory.takeObject();
}

void PDFObjectFactory::beginArray()
{
    m_items.emplace_back(ItemType::Array, PDFArrayBuilder());
}

void PDFObjectFactory::endArray()
{
    Item topItem = qMove(m_items.back());
    Q_ASSERT(topItem.type == ItemType::Array);
    m_items.pop_back();
    addObject(PDFObject::createArray(qMove(std::get<PDFArrayBuilder>(topItem.object))));
}

void PDFObjectFactory::beginDictionary()
{
    m_items.emplace_back(ItemType::Dictionary, PDFDictionaryBuilder());
}

void PDFObjectFactory::endDictionary()
{
    Item topItem = qMove(m_items.back());
    Q_ASSERT(topItem.type == ItemType::Dictionary);
    m_items.pop_back();
    addObject(PDFObject::createDictionary(qMove(std::get<PDFDictionaryBuilder>(topItem.object))));
}

void PDFObjectFactory::beginDictionaryItem(const QByteArray& name)
{
    m_items.emplace_back(ItemType::DictionaryItem, name, PDFObject());
}

void PDFObjectFactory::endDictionaryItem()
{
    Item topItem = qMove(m_items.back());
    Q_ASSERT(topItem.type == ItemType::DictionaryItem);
    m_items.pop_back();

    Item& dictionaryItem = m_items.back();
    Q_ASSERT(dictionaryItem.type == ItemType::Dictionary);
    std::get<PDFDictionaryBuilder>(dictionaryItem.object).addEntry(PDFInplaceOrMemoryString(qMove(topItem.itemName)), qMove(std::get<PDFObject>(topItem.object)));
}

PDFObjectFactory& PDFObjectFactory::operator<<(const PDFDestination& destination)
{
    if (!destination.isValid())
    {
        *this << PDFObject();
        return *this;
    }

    if (destination.isNamedDestination())
    {
        *this << WrapName(destination.getName());
    }
    else
    {
        beginArray();

        // Destination
        if (destination.getPageReference().isValid())
        {
            *this << destination.getPageReference();
        }
        else
        {
            *this << destination.getPageIndex();
        }

        // Type
        QByteArray type;

        switch (destination.getDestinationType())
        {
            case DestinationType::XYZ:
                type = "XYZ";
                break;

            case DestinationType::Fit:
                type = "Fit";
                break;

            case DestinationType::FitH:
                type = "FitH";
                break;

            case DestinationType::FitV:
                type = "FitV";
                break;

            case DestinationType::FitR:
                type = "FitR";
                break;

            case DestinationType::FitB:
                type = "FitB";
                break;

            case DestinationType::FitBH:
                type = "FitBH";
                break;

            case DestinationType::FitBV:
                type = "FitBV";
                break;

            default:
                Q_ASSERT(false);
                break;
        }

        *this << WrapName(type);

        auto appendNumberOrNull = [this](PDFReal value)
        {
            if (std::isfinite(value))
            {
                *this << value;
            }
            else
            {
                *this << PDFObject();
            }
        };

        switch (destination.getDestinationType())
        {
            case DestinationType::XYZ:
                appendNumberOrNull(destination.getLeft());
                appendNumberOrNull(destination.getTop());
                appendNumberOrNull(destination.getZoom());
                break;

            case DestinationType::FitH:
                appendNumberOrNull(destination.getTop());
                break;

            case DestinationType::FitV:
                appendNumberOrNull(destination.getLeft());
                break;

            case DestinationType::FitR:
                appendNumberOrNull(destination.getLeft());
                appendNumberOrNull(destination.getBottom());
                appendNumberOrNull(destination.getRight());
                appendNumberOrNull(destination.getTop());
                break;

            case DestinationType::FitBH:
                appendNumberOrNull(destination.getTop());
                break;

            case DestinationType::FitBV:
                appendNumberOrNull(destination.getLeft());
                break;

            default:
                break;
        }

        endArray();
    }

    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(FileAttachmentIcon icon)
{
    switch (icon)
    {
        case FileAttachmentIcon::Graph:
            *this << WrapName("Graph");
            break;

        case FileAttachmentIcon::Paperclip:
            *this << WrapName("Paperclip");
            break;

        case FileAttachmentIcon::PushPin:
            *this << WrapName("PushPin");
            break;

        case FileAttachmentIcon::Tag:
            *this << WrapName("Tag");
            break;

        default:
            Q_ASSERT(false);
            break;
    }

    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(Stamp stamp)
{
    switch (stamp)
    {
        case Stamp::Approved:
            *this << WrapName("Approved");
            break;

        case Stamp::AsIs:
            *this << WrapName("AsIs");
            break;

        case Stamp::Confidential:
            *this << WrapName("Confidential");
            break;

        case Stamp::Departmental:
            *this << WrapName("Departmental");
            break;

        case Stamp::Draft:
            *this << WrapName("Draft");
            break;

        case Stamp::Experimental:
            *this << WrapName("Experimental");
            break;

        case Stamp::Expired:
            *this << WrapName("Expired");
            break;

        case Stamp::Final:
            *this << WrapName("Final");
            break;

        case Stamp::ForComment:
            *this << WrapName("ForComment");
            break;

        case Stamp::ForPublicRelease:
            *this << WrapName("ForPublicRelease");
            break;

        case Stamp::NotApproved:
            *this << WrapName("NotApproved");
            break;

        case Stamp::NotForPublicRelease:
            *this << WrapName("NotForPublicRelease");
            break;

        case Stamp::Sold:
            *this << WrapName("Sold");
            break;

        case Stamp::TopSecret:
            *this << WrapName("TopSecret");
            break;

        default:
            Q_ASSERT(false);
            break;
    }

    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(const PDFObject& object)
{
    addObject(object);
    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(AnnotationBorderStyle style)
{
    switch (style)
    {
        case AnnotationBorderStyle::Solid:
            *this << WrapName("S");
            break;

        case AnnotationBorderStyle::Dashed:
            *this << WrapName("D");
            break;

        case AnnotationBorderStyle::Beveled:
            *this << WrapName("B");
            break;

        case AnnotationBorderStyle::Inset:
            *this << WrapName("I");
            break;

        case AnnotationBorderStyle::Underline:
            *this << WrapName("U");
            break;

        default:
            Q_ASSERT(false);
            break;
    }

    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(PDFDictionaryBuilder dictionary)
{
    *this << PDFObject::createDictionary(std::move(dictionary));
    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(const QDateTime& dateTime)
{
    addObject(PDFObject::createString(PDFEncoding::convertDateTimeToString(dateTime)));
    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(const QPointF& point)
{
    *this << point.x();
    *this << point.y();
    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(AnnotationLineEnding lineEnding)
{
    switch (lineEnding)
    {
        case AnnotationLineEnding::Square:
            *this << WrapName("Square");
            break;

        case AnnotationLineEnding::Circle:
            *this << WrapName("Circle");
            break;

        case AnnotationLineEnding::Diamond:
            *this << WrapName("Diamond");
            break;

        case AnnotationLineEnding::OpenArrow:
            *this << WrapName("OpenArrow");
            break;

        case AnnotationLineEnding::ClosedArrow:
            *this << WrapName("ClosedArrow");
            break;

        case AnnotationLineEnding::Butt:
            *this << WrapName("Butt");
            break;

        case AnnotationLineEnding::ROpenArrow:
            *this << WrapName("ROpenArrow");
            break;

        case AnnotationLineEnding::RClosedArrow:
            *this << WrapName("RClosedArrow");
            break;

        case AnnotationLineEnding::Slash:
            *this << WrapName("Slash");
            break;

        case AnnotationLineEnding::None:
        default:
            *this << WrapName("None");
            break;
    }

    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(WrapString string)
{
    addObject(PDFObject::createString(qMove(string.string)));
    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(WrapFreeTextAlignment alignment)
{
    if (alignment.alignment.testFlag(Qt::AlignLeft))
    {
        *this << 0;
    }
    else if (alignment.alignment.testFlag(Qt::AlignHCenter))
    {
        *this << 1;
    }
    else if (alignment.alignment.testFlag(Qt::AlignRight))
    {
        *this << 2;
    }
    else
    {
        // Default is left alignment
        *this << 0;
    }
    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(LinkHighlightMode mode)
{
    switch (mode)
    {
        case LinkHighlightMode::None:
        {
            *this << WrapName("N");
            break;
        }

        case LinkHighlightMode::Invert:
        {
            *this << WrapName("I");
            break;
        }

        case LinkHighlightMode::Outline:
        {
            *this << WrapName("O");
            break;
        }

        case LinkHighlightMode::Push:
        {
            *this << WrapName("P");
            break;
        }

        default:
            Q_ASSERT(false);
            break;
    }

    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(TextAnnotationIcon icon)
{
    switch (icon)
    {
        case TextAnnotationIcon::Comment:
        {
            *this << WrapName("Comment");
            break;
        }

        case TextAnnotationIcon::Help:
        {
            *this << WrapName("Help");
            break;
        }

        case TextAnnotationIcon::Insert:
        {
            *this << WrapName("Insert");
            break;
        }

        case TextAnnotationIcon::Key:
        {
            *this << WrapName("Key");
            break;
        }

        case TextAnnotationIcon::NewParagraph:
        {
            *this << WrapName("NewParagraph");
            break;
        }

        case TextAnnotationIcon::Note:
        {
            *this << WrapName("Note");
            break;
        }

        case TextAnnotationIcon::Paragraph:
        {
            *this << WrapName("Paragraph");
            break;
        }

        default:
        {
            Q_ASSERT(false);
        }
    }

    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(PageRotation pageRotation)
{
    switch (pageRotation)
    {
        case pdf::PageRotation::None:
            *this << PDFInteger(0);
            break;
        case pdf::PageRotation::Rotate90:
            *this << PDFInteger(90);
            break;
        case pdf::PageRotation::Rotate180:
            *this << PDFInteger(180);
            break;
        case pdf::PageRotation::Rotate270:
            *this << PDFInteger(270);
            break;

        default:
            Q_ASSERT(false);
    }

    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(WrapEmptyArray)
{
    beginArray();
    endArray();
    return *this;
}

PDFObject PDFObjectFactory::createTextString(QString textString)
{
    if (!PDFEncoding::canConvertToEncoding(textString, PDFEncoding::Encoding::PDFDoc, nullptr))
    {
        // Use unicode encoding
        QByteArray ba;

        {
            QTextStream textStream(&ba, QIODevice::WriteOnly);
            textStream.setEncoding(QStringConverter::Utf16BE);
            textStream.setGenerateByteOrderMark(true);
            textStream << textString;
        }

        return PDFObject::createString(qMove(ba));
    }
    else
    {
        // Use PDF document encoding
        return PDFObject::createString(PDFEncoding::convertToEncoding(textString, PDFEncoding::Encoding::PDFDoc));
    }
}

PDFObjectFactory& PDFObjectFactory::operator<<(QString textString)
{
    addObject(createTextString(textString));
    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(WrapAnnotationColor color)
{
    if (color.color.isValid())
    {
        // Jakub Melka: we will decide, if we have gray/rgb/cmyk color
        QColor value = color.color;
        if (value.spec() == QColor::Cmyk)
        {
            *this << std::initializer_list<PDFReal>{ value.cyanF(), value.magentaF(), value.yellowF(), value.blackF() };
        }
        else if (qIsGray(value.rgb()))
        {
            *this << std::initializer_list<PDFReal>{ value.redF() };
        }
        else
        {
            *this << std::initializer_list<PDFReal>{ value.redF(), value.greenF(), value.blueF() };
        }
    }
    else
    {
        addObject(PDFObject::createNull());
    }

    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(WrapCurrentDateTime)
{
    addObject(PDFObject::createString(PDFEncoding::convertDateTimeToString(QDateTime::currentDateTime())));
    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(const QRectF& value)
{
    *this << std::initializer_list<PDFReal>{ value.left(), value.top(), value.right(), value.bottom() };
    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(int value)
{
    *this << PDFInteger(value);
    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(PDFFormSubmitFlags flags)
{
    *this << PDFInteger(flags);
    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(WrapName wrapName)
{
    addObject(PDFObject::createName(qMove(wrapName.name)));
    return *this;
}

PDFObject PDFObjectFactory::takeObject()
{
    Q_ASSERT(m_items.size() == 1);
    Q_ASSERT(m_items.back().type == ItemType::Object);
    PDFObject result = qMove(std::get<PDFObject>(m_items.back().object));
    m_items.clear();
    return result;
}

void PDFObjectFactory::addObject(PDFObject object)
{
    if (m_items.empty())
    {
        m_items.emplace_back(ItemType::Object, qMove(object));
        return;
    }

    Item& topItem = m_items.back();
    switch (topItem.type)
    {
        case ItemType::Object:
            // Just override the object
            topItem.object = qMove(object);
            break;

        case ItemType::Dictionary:
            // Do not do anything - we are inside dictionary
            break;

        case ItemType::DictionaryItem:
            // Add item to dictionary item
            topItem.object = qMove(object);
            break;

        case ItemType::Array:
            std::get<PDFArrayBuilder>(topItem.object).appendItem(qMove(object));
            break;

        default:
            Q_ASSERT(false);
            break;
    }
}

PDFObjectFactory& PDFObjectFactory::operator<<(std::nullptr_t)
{
    addObject(PDFObject::createNull());
    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(bool value)
{
    addObject(PDFObject::createBool(value));
    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(PDFReal value)
{
    addObject(PDFObject::createReal(value));
    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(PDFInteger value)
{
    addObject(PDFObject::createInteger(value));
    return *this;
}

PDFObjectFactory& PDFObjectFactory::operator<<(PDFObjectReference value)
{
    addObject(PDFObject::createReference(value));
    return *this;
}

PDFDocumentBuilder::PDFDocumentBuilder() :
    m_version(1, 7)
{
    createDocument();
}

PDFDocumentBuilder::PDFDocumentBuilder(const PDFDocument* document) :
    m_storage(document->getStorage()),
    m_version(document->getInfo()->version)
{

}

PDFDocumentBuilder::PDFDocumentBuilder(const PDFObjectStorage& storage, PDFVersion version) :
    m_storage(storage),
    m_version(version)
{

}

void PDFDocumentBuilder::reset()
{
    *this = PDFDocumentBuilder();
}

void PDFDocumentBuilder::createDocument()
{
    if (!m_storage.getObjects().empty())
    {
        reset();
    }

    addObject(PDFObject::createNull());
    PDFObjectReference catalog = createCatalog();
    PDFObject trailerDictionary = createTrailerDictionary(catalog);
    m_storage.updateTrailerDictionary(trailerDictionary);
    m_storage.setSecurityHandler(PDFSecurityHandlerPointer(new PDFNoneSecurityHandler()));
}

void PDFDocumentBuilder::setDocument(const PDFDocument* document)
{
    m_storage = document->getStorage();
    m_version = document->getInfo()->version;
}

PDFDocument PDFDocumentBuilder::build()
{
    updateTrailerDictionary(m_storage.getObjects().size());
    return PDFDocument(PDFObjectStorage(m_storage), m_version, QByteArray());
}

void PDFDocumentBuilder::replaceObjectsByReferences(PDFDictionaryBuilder& dictionary)
{
    for (size_t i = 0; i < dictionary.getCount(); ++i)
    {
        const PDFObject& object = dictionary.getValue(i);
        if (!object.isReference())
        {
            auto key = dictionary.getKey(i);
            dictionary.setEntry(key, PDFObject::createReference(addObject(replaceNestedStreamsByReferences(object))));
        }
    }
}

PDFObject PDFDocumentBuilder::replaceNestedStreamsByReferences(const PDFObject& object)
{
    auto processChild = [this](const PDFObject& child) -> PDFObject
    {
        if (child.isStream())
        {
            return PDFObject::createReference(addObject(replaceNestedStreamsByReferences(child)));
        }

        if (child.isDictionary() || child.isArray())
        {
            return replaceNestedStreamsByReferences(child);
        }

        return child;
    };

    switch (object.getType())
    {
        case PDFObject::Type::Dictionary:
        {
            const PDFDictionary* dictionary = object.getDictionary();
            std::vector<PDFDictionary::DictionaryEntry> entries;
            entries.reserve(dictionary->getCount());
            for (size_t i = 0; i < dictionary->getCount(); ++i)
            {
                entries.emplace_back(dictionary->getKey(i), processChild(dictionary->getValue(i)));
            }
            return PDFObject::createDictionary(qMove(entries));
        }

        case PDFObject::Type::Array:
        {
            const PDFArray* array = object.getArray();
            std::vector<PDFObject> items;
            items.reserve(array->getCount());
            for (size_t i = 0; i < array->getCount(); ++i)
            {
                items.emplace_back(processChild(array->getItem(i)));
            }
            return PDFObject::createArray(qMove(items));
        }

        case PDFObject::Type::Stream:
        {
            const PDFStream* stream = object.getStream();
            PDFObject processedDictionary = replaceNestedStreamsByReferences(PDFObject::createDictionary(PDFDictionaryBuilder(*stream->getDictionary())));
            Q_ASSERT(processedDictionary.isDictionary());
            return PDFObject::createStream(PDFStream(PDFDictionaryBuilder(*processedDictionary.getDictionary()), QByteArray(*stream->getContent())));
        }

        default:
            return object;
    }
}

QByteArray PDFDocumentBuilder::getDecodedStream(const PDFStream* stream) const
{
    return m_storage.getDecodedStream(stream);
}

std::array<PDFReal, 4> PDFDocumentBuilder::getAnnotationReductionRectangle(const QRectF& boundingRect, const QRectF& innerRect) const
{
    // Jakub Melka: the differences are stored in the order left, bottom, right, top
    // of the PDF coordinate system. The rectangles are in the page space, where the
    // y axis points upwards, so QRectF::top() is the bottom edge and QRectF::bottom()
    // is the top edge (the same convention is used, when the entry RD is parsed).
    return { qAbs(innerRect.left() - boundingRect.left()), qAbs(innerRect.top() - boundingRect.top()), qAbs(boundingRect.right() - innerRect.right()), qAbs(boundingRect.bottom() - innerRect.bottom()) };
}

PDFPageContentStreamBuilder::PDFPageContentStreamBuilder(PDFDocumentBuilder* builder,
                                                         PDFContentStreamBuilder::CoordinateSystem coordinateSystem,
                                                         Mode mode) :
    m_documentBuilder(builder),
    m_contentStreamBuilder(nullptr),
    m_coordinateSystem(coordinateSystem),
    m_mode(mode)
{

}

QPainter* PDFPageContentStreamBuilder::begin(PDFObjectReference page)
{
    if (m_contentStreamBuilder)
    {
        // Invalid call to begin function
        return nullptr;
    }

    const PDFObjectStorage* storage = m_documentBuilder->getStorage();
    const PDFDictionary* pageDictionary = storage->getDictionaryFromObject(storage->getObject(page));
    if (!pageDictionary)
    {
        return nullptr;
    }

    PDFDocumentDataLoaderDecorator loader(storage);
    QRectF mediaBox = loader.readRectangle(pageDictionary->get("MediaBox"), QRectF());
    if (!mediaBox.isValid())
    {
        return nullptr;
    }

    m_pageReference = page;
    m_contentStreamBuilder = new PDFContentStreamBuilder(mediaBox.size(), m_coordinateSystem);
    return m_contentStreamBuilder->begin();
}

QPainter* PDFPageContentStreamBuilder::beginNewPage(QRectF mediaBox)
{
    return begin(m_documentBuilder->appendPage(mediaBox));
}

void PDFPageContentStreamBuilder::end(QPainter* painter)
{
    if (!m_contentStreamBuilder)
    {
        return;
    }

    PDFContentStreamBuilder::ContentStream contentStream = m_contentStreamBuilder->end(painter);

    delete m_contentStreamBuilder;
    m_contentStreamBuilder = nullptr;

    // Update page's content stream

    std::vector<PDFObject> copiedObjects = m_documentBuilder->copyFrom({ contentStream.resources, contentStream.contents }, contentStream.document.getStorage(), true);
    Q_ASSERT(copiedObjects.size() == 2);

    PDFObjectReference resourcesReference = copiedObjects[0].getReference();
    PDFObjectReference contentsReference = copiedObjects[1].getReference();

    if (m_mode == Mode::Replace)
    {
        PDFObjectFactory pageUpdateFactory;

        pageUpdateFactory.beginDictionary();

        pageUpdateFactory.beginDictionaryItem("Contents");
        pageUpdateFactory << contentsReference;
        pageUpdateFactory.endDictionaryItem();

        pageUpdateFactory.beginDictionaryItem("Resources");
        pageUpdateFactory << resourcesReference;
        pageUpdateFactory.endDictionaryItem();

        pageUpdateFactory.endDictionary();

        m_documentBuilder->mergeTo(m_pageReference, pageUpdateFactory.takeObject());
    }
    else
    {
        std::vector<PDFObjectReference> contentReferences;
        PDFObject pageObject = m_documentBuilder->getObjectByReference(m_pageReference);

        if (pageObject.isDictionary())
        {
            const PDFDictionary* pageDictionary = pageObject.getDictionary();
            const PDFObject& oldContents = pageDictionary->get("Contents");
            const PDFObject& oldContentsObject = m_documentBuilder->getObject(oldContents);

            if (oldContentsObject.isStream())
            {
                if (oldContents.isReference())
                {
                    contentReferences.push_back(oldContents.getReference());
                }
            }
            else if (oldContentsObject.isArray())
            {
                const PDFArray* contentsArray = oldContentsObject.getArray();
                for (const PDFObject& object : *contentsArray)
                {
                    if (object.isReference())
                    {
                        contentReferences.push_back(object.getReference());
                    }
                }
            }

            PDFObject oldResourcesObject = m_documentBuilder->getObject(pageDictionary->get("Resources"));
            oldResourcesObject = removeDictionaryReferencesFromResources(oldResourcesObject);
            replaceResources(contentsReference, resourcesReference, oldResourcesObject);
            m_documentBuilder->mergeTo(resourcesReference, oldResourcesObject);
        }

        switch (m_mode)
        {
            case Mode::PlaceBefore:
                contentReferences.insert(contentReferences.begin(), contentsReference);
                break;

            case Mode::PlaceAfter:
                contentReferences.push_back(contentsReference);
                break;

            default:
                Q_ASSERT(false);
                break;
        }

        PDFObjectFactory pageUpdateFactory;

        pageUpdateFactory.beginDictionary();

        pageUpdateFactory.beginDictionaryItem("Contents");
        pageUpdateFactory << contentReferences;
        pageUpdateFactory.endDictionaryItem();

        pageUpdateFactory.beginDictionaryItem("Resources");
        pageUpdateFactory << resourcesReference;
        pageUpdateFactory.endDictionaryItem();

        pageUpdateFactory.endDictionary();

        m_documentBuilder->mergeTo(m_pageReference, pageUpdateFactory.takeObject());
    }
}

PDFObject PDFPageContentStreamBuilder::removeDictionaryReferencesFromResources(PDFObject resources)
{
    PDFObjectFactory resourcesBuilder;

    resources = m_documentBuilder->getObject(resources);
    if (resources.isDictionary())
    {
        resourcesBuilder.beginDictionary();

        const PDFDictionary* resourcesDictionary = resources.getDictionary();
        const size_t count = resourcesDictionary->getCount();
        for (size_t i = 0; i < count; ++i)
        {
            PDFObject object = m_documentBuilder->getObject(resourcesDictionary->getValue(i));

            if (object.isNull())
            {
                continue;
            }

            resourcesBuilder.beginDictionaryItem(resourcesDictionary->getKey(i).getString());
            resourcesBuilder << object;
            resourcesBuilder.endDictionaryItem();
        }

        resourcesBuilder.endDictionary();
        resources = resourcesBuilder.takeObject();
    }

    return resources;
}

void PDFPageContentStreamBuilder::replaceResources(PDFObjectReference contentStreamReference,
                                                   PDFObjectReference resourcesReference,
                                                   PDFObject oldResources)
{
    PDFObject newResources = m_documentBuilder->getObjectByReference(resourcesReference);
    oldResources = m_documentBuilder->getObject(oldResources);
    PDFObject contentStreamObject = m_documentBuilder->getObjectByReference(contentStreamReference);

    std::vector<std::pair<QByteArray, QByteArray>> renamings;

    if (oldResources.isDictionary() && newResources.isDictionary())
    {
        PDFObjectFactory renamedResourcesDictionary;

        renamedResourcesDictionary.beginDictionary();

        const PDFDictionary* oldResourcesDictionary = oldResources.getDictionary();
        const PDFDictionary* newResourcesDictionary = newResources.getDictionary();
        const size_t count = newResourcesDictionary->getCount();
        for (size_t i = 0; i < count; ++i)
        {
            const PDFInplaceOrMemoryString& key = newResourcesDictionary->getKey(i);
            QByteArray keyString = key.getString();

            // Process current resource key
            renamedResourcesDictionary.beginDictionaryItem(keyString);

            if (oldResourcesDictionary->hasKey(keyString))
            {
                const PDFObject& newResourcesSubdictionaryObject = m_documentBuilder->getObject(newResourcesDictionary->getValue(i));
                const PDFObject& oldResourcesSubdictionaryObject = m_documentBuilder->getObject(oldResourcesDictionary->get(keyString));
                if (oldResourcesSubdictionaryObject.isDictionary() && newResourcesSubdictionaryObject.isDictionary())
                {
                    // Jakub Melka: Rename items, which are in both dictionaries
                    const PDFDictionary* oldSd = oldResourcesSubdictionaryObject.getDictionary();
                    const PDFDictionary* newSd = newResourcesSubdictionaryObject.getDictionary();

                    renamedResourcesDictionary.beginDictionary();

                    const size_t subcount = newSd->getCount();
                    for (size_t j = 0; j < subcount; ++j)
                    {
                        const PDFInplaceOrMemoryString& subkey = newSd->getKey(j);
                        QByteArray subkeyString = subkey.getString();
                        if (oldSd->hasKey(subkeyString))
                        {
                            // Jakub Melka: we must rename the item
                            QByteArray newSubkeyString = subkeyString;
                            int k = 0;
                            while (oldSd->hasKey(newSubkeyString))
                            {
                                newSubkeyString = subkeyString + "_" + QByteArray::number(++k);
                            }
                            renamings.emplace_back(std::make_pair(subkeyString, newSubkeyString));
                            subkeyString = newSubkeyString;
                        }

                        renamedResourcesDictionary.beginDictionaryItem(subkeyString);
                        renamedResourcesDictionary << newSd->getValue(j);
                        renamedResourcesDictionary.endDictionaryItem();
                    }

                    renamedResourcesDictionary.endDictionary();
                }
                else
                {
                    renamedResourcesDictionary << newResourcesDictionary->getValue(i);
                }
            }
            else
            {
                renamedResourcesDictionary << newResourcesDictionary->getValue(i);
            }

            renamedResourcesDictionary.endDictionaryItem();
        }

        renamedResourcesDictionary.endDictionary();
        m_documentBuilder->setObject(resourcesReference, renamedResourcesDictionary.takeObject());
    }

    if (contentStreamObject.isStream())
    {
        QByteArray decodedStream = m_documentBuilder->getDecodedStream(contentStreamObject.getStream());
        decodedStream = decodedStream.trimmed();

        // Append save/restore state
        if (!decodedStream.startsWith("q "))
        {
            decodedStream.prepend("q ");
            decodedStream.append(" Q");
        }

        // Replace all occurences in the stream
        for (const auto& item : renamings)
        {
            QByteArray oldName = item.first;
            QByteArray newName = item.second;

            oldName.prepend('/');
            newName.prepend('/');

            int currentPos = 0;
            int oldNameIndex = decodedStream.indexOf(oldName, currentPos);
            while (oldNameIndex != -1)
            {
                const int whiteSpacePosition = oldNameIndex + oldName.size();
                if (whiteSpacePosition < decodedStream.size() && !PDFLexicalAnalyzer::isWhitespace(decodedStream[whiteSpacePosition]))
                {
                    currentPos = oldNameIndex + 1;
                    oldNameIndex = decodedStream.indexOf(oldName, currentPos);
                    continue;
                }

                decodedStream.replace(oldNameIndex, oldName.length(), newName);
                currentPos = oldNameIndex + 1;
                oldNameIndex = decodedStream.indexOf(oldName, currentPos);
            }
        }

        PDFArrayBuilder array;
        array.appendItem(PDFObject::createName("FlateDecode"));

        // Compress the content stream
        QByteArray compressedData = PDFFlateDecodeFilter::compress(decodedStream);
        PDFDictionaryBuilder updatedDictionary(*contentStreamObject.getStream()->getDictionary());
        updatedDictionary.setEntry(PDFInplaceOrMemoryString("Length"), PDFObject::createInteger(compressedData.size()));
        updatedDictionary.setEntry(PDFInplaceOrMemoryString("Filter"), PDFObject::createArray(qMove(array)));
        PDFObject newContentStream = PDFObject::createStream(PDFStream(qMove(updatedDictionary), qMove(compressedData)));
        m_documentBuilder->setObject(contentStreamReference, std::move(newContentStream));
    }
}

PDFObjectReference PDFDocumentBuilder::createAnnotationImage(PDFObjectReference page,
                                                             QRectF rectangle,
                                                             const QImage& image,
                                                             QString title,
                                                             QString subject,
                                                             QString contents)
{
    rectangle = rectangle.normalized();
    if (image.isNull() || !rectangle.isValid())
    {
        return PDFObjectReference();
    }

    // Appearance stream: the image fills the form box (0, 0, width, height),
    // which is mapped onto the rectangle of the annotation.
    const QSizeF size = rectangle.size();
    PDFContentStreamBuilder contentBuilder(size, PDFContentStreamBuilder::CoordinateSystem::Qt);
    QPainter* painter = contentBuilder.begin();
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->drawImage(QRectF(QPointF(0.0, 0.0), size), image);
    PDFContentStreamBuilder::ContentStream contentStream = contentBuilder.end(painter);

    std::vector<PDFObject> copiedObjects = copyFrom({ contentStream.resources, contentStream.contents }, contentStream.document.getStorage(), true);
    Q_ASSERT(copiedObjects.size() == 2);
    const PDFObjectReference resourcesReference = copiedObjects[0].getReference();
    const PDFObjectReference formReference = copiedObjects[1].getReference();

    PDFObjectFactory formFactory;
    formFactory.beginDictionary();
    formFactory.beginDictionaryItem("Type");
    formFactory << WrapName("XObject");
    formFactory.endDictionaryItem();
    formFactory.beginDictionaryItem("Subtype");
    formFactory << WrapName("Form");
    formFactory.endDictionaryItem();
    formFactory.beginDictionaryItem("BBox");
    formFactory << QRectF(QPointF(0.0, 0.0), size);
    formFactory.endDictionaryItem();
    formFactory.beginDictionaryItem("Resources");
    formFactory << resourcesReference;
    formFactory.endDictionaryItem();
    formFactory.endDictionary();
    mergeTo(formReference, formFactory.takeObject());

    PDFObjectFactory objectBuilder;
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Stamp");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << rectangle;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder << 4;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Name");
    objectBuilder << WrapName(IMAGE_STAMP_NAME);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("M");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << title;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Contents");
    objectBuilder << contents;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subj");
    objectBuilder << subject;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("AP");
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("N");
    objectBuilder << formReference;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    appendTo(page, objectBuilder.takeObject());
    return annotationObject;
}

bool PDFDocumentBuilder::hasCustomStampAppearance(PDFObjectReference annotationReference) const
{
    const PDFDictionary* dictionary = m_storage.getDictionaryFromObject(m_storage.getObjectByReference(annotationReference));
    if (!dictionary || !dictionary->hasKey("AP"))
    {
        return false;
    }

    const PDFObject& subtype = m_storage.getObject(dictionary->get("Subtype"));
    if (!subtype.isName() || subtype.getString() != "Stamp")
    {
        return false;
    }

    const PDFObject& name = m_storage.getObject(dictionary->get("Name"));
    if (!name.isName())
    {
        return false;
    }

    // Standard stamp names (PDF 2.0, 12.5.6.12), their appearance can be generated
    static const std::set<QByteArray> standardNames = { "Approved", "Experimental", "NotApproved", "AsIs", "Expired", "NotForPublicRelease",
                                                        "Confidential", "Final", "Sold", "Departmental", "ForComment", "TopSecret",
                                                        "Draft", "ForPublicRelease" };
    return !standardNames.count(name.getString());
}

void PDFDocumentBuilder::updateAnnotationAppearanceStreams(PDFObjectReference annotationReference, bool missingOnly)
{
    PDFAnnotationPtr annotation = PDFAnnotation::parse(&m_storage, annotationReference);
    if (!annotation)
    {
        return;
    }

    // inkpage: a custom stamp (for example an image) displays its own appearance, which
    // cannot be generated again - it would be replaced by the text of a standard stamp
    if (hasCustomStampAppearance(annotationReference))
    {
        return;
    }

    if (const PDFHighlightAnnotation* highlightAnnotation = dynamic_cast<const PDFHighlightAnnotation*>(annotation.data()))
    {
        // Generate highlight appearance stream manually, so BM/opacity is explicit
        // and consistent in external viewers.
        if (updateHighlightAnnotationAppearanceStream(annotationReference, highlightAnnotation))
        {
            return;
        }
    }

    // Jakub Melka: the entry P of the annotation is optional, so the page
    // is searched in the page tree, if the annotation does not refer to it.
    const PDFDictionary* pageDictionary = m_storage.getDictionaryFromObject(m_storage.getObject(annotation->getPageReference()));
    if (!pageDictionary)
    {
        pageDictionary = m_storage.getDictionaryFromObject(m_storage.getObject(PDFAnnotationManipulator::findAnnotationPage(&m_storage, annotationReference)));
    }

    // The media box is inheritable, so it can be defined by a node
    // of the page tree instead of the page itself.
    PDFDocumentDataLoaderDecorator loader(&m_storage);
    QRectF mediaBox;
    std::set<const PDFDictionary*> visitedNodes;
    while (pageDictionary && !mediaBox.isValid() && visitedNodes.insert(pageDictionary).second)
    {
        mediaBox = loader.readRectangle(pageDictionary->get("MediaBox"), QRectF());
        pageDictionary = m_storage.getDictionaryFromObject(pageDictionary->get("Parent"));
    }

    if (!mediaBox.isValid())
    {
        return;
    }

    std::vector<PDFAppeareanceStreams::Key> keys = annotation->getDrawKeys(m_formManager);
    if (missingOnly)
    {
        const std::vector<PDFAppeareanceStreams::Key> existingKeys = annotation->getAppearanceStreams().getAppearanceKeys();
        keys.erase(std::remove_if(keys.begin(), keys.end(), [&existingKeys](const PDFAppeareanceStreams::Key& key) { return std::find(existingKeys.cbegin(), existingKeys.cend(), key) != existingKeys.cend(); }), keys.end());
    }

    std::map<PDFAppeareanceStreams::Key, PDFObjectReference> appearanceStreams;

    QRectF boundingRectangle;
    for (const PDFAppeareanceStreams::Key& key : keys)
    {
        PDFContentStreamBuilder builder(mediaBox.size(), PDFContentStreamBuilder::CoordinateSystem::PDF);

        AnnotationDrawParameters parameters;
        parameters.annotation = annotation.data();
        parameters.key = key;
        parameters.painter = builder.begin();
        parameters.formManager = m_formManager;
        annotation->draw(parameters);
        PDFContentStreamBuilder::ContentStream contentStream = builder.end(parameters.painter);

        if (!parameters.boundingRectangle.isValid() || !contentStream.pageObject.isValid())
        {
            // Invalid stream, do nothing
            continue;
        }

        boundingRectangle = boundingRectangle.united(parameters.boundingRectangle);

        std::vector<PDFObject> copiedObjects = copyFrom({ contentStream.resources, contentStream.contents }, contentStream.document.getStorage(), true);
        Q_ASSERT(copiedObjects.size() == 2);

        PDFObjectReference resourcesReference = copiedObjects[0].getReference();
        PDFObjectReference formReference = copiedObjects[1].getReference();

        // Create form object
        PDFObjectFactory formFactory;

        formFactory.beginDictionary();

        formFactory.beginDictionaryItem("Type");
        formFactory << WrapName("XObject");
        formFactory.endDictionaryItem();

        formFactory.beginDictionaryItem("Subtype");
        formFactory << WrapName("Form");
        formFactory.endDictionaryItem();

        formFactory.beginDictionaryItem("BBox");
        formFactory << parameters.boundingRectangle;
        formFactory.endDictionaryItem();

        formFactory.beginDictionaryItem("Resources");
        formFactory << resourcesReference;
        formFactory.endDictionaryItem();

        formFactory.endDictionary();

        mergeTo(formReference, formFactory.takeObject());

        // inkpage: the blend mode of the annotation (for example Multiply of the highlighter)
        // is written into the appearance stream, the painter used to draw it ignores it
        const BlendMode blendMode = annotation->getBlendMode();
        if (blendMode != BlendMode::Normal && blendMode != BlendMode::Compatible && blendMode != BlendMode::Invalid)
        {
            formReference = createBlendModeAppearanceStream(formReference, parameters.boundingRectangle, blendMode);
        }

        appearanceStreams[key] = formReference;
    }

    if (!appearanceStreams.empty())
    {
        PDFObjectFactory asDictionaryFactory;
        asDictionaryFactory.beginDictionary();

        auto it = appearanceStreams.cbegin();
        while (it != appearanceStreams.cend())
        {
            const PDFAppeareanceStreams::Key& key = it->first;

            auto itEnd = std::next(it);
            while (itEnd != appearanceStreams.cend() && itEnd->first.first == key.first)
            {
                ++itEnd;
            }

            QByteArray name;
            switch (key.first)
            {
                case PDFAppeareanceStreams::Appearance::Normal:
                    name = "N";
                    break;
                case PDFAppeareanceStreams::Appearance::Rollover:
                    name = "R";
                    break;
                case PDFAppeareanceStreams::Appearance::Down:
                    name = "D";
                    break;

                default:
                    Q_ASSERT(false);
                    break;
            }

            asDictionaryFactory.beginDictionaryItem(name);
            const size_t streamCount = std::distance(it, itEnd);
            if (streamCount == 1 && it->first.second.isEmpty())
            {
                // Single appearance stream without the appearance state. Stream of the appearance
                // state is always written to the dictionary of the states, so its name is not lost
                // and it is merged with the streams of the other states of the annotation.
                asDictionaryFactory << it->second;
            }
            else
            {
                asDictionaryFactory.beginDictionary();
                for (; it != itEnd; ++it)
                {
                    asDictionaryFactory.beginDictionaryItem(it->first.second);
                    asDictionaryFactory << it->second;
                    asDictionaryFactory.endDictionaryItem();
                }
                asDictionaryFactory.endDictionary();
            }
            asDictionaryFactory.endDictionaryItem();

            it = itEnd;
        }

        asDictionaryFactory.endDictionary();

        PDFObjectFactory annotationFactory;
        annotationFactory.beginDictionary();

        annotationFactory.beginDictionaryItem("Rect");
        annotationFactory << boundingRectangle;
        annotationFactory.endDictionaryItem();

        annotationFactory.beginDictionaryItem("AP");
        annotationFactory << asDictionaryFactory.takeObject();
        annotationFactory.endDictionaryItem();

        annotationFactory.endDictionary();

        mergeTo(annotationReference, annotationFactory.takeObject());
    }
}

bool PDFDocumentBuilder::updateHighlightAnnotationAppearanceStream(PDFObjectReference annotationReference,
                                                                   const PDFHighlightAnnotation* annotation)
{
    if (!annotation || annotation->getType() != AnnotationType::Highlight)
    {
        return false;
    }

    const PDFAnnotationQuadrilaterals& highlightArea = annotation->getHiglightArea();
    const PDFAnnotationQuadrilaterals::Quadrilaterals& quadrilaterals = highlightArea.getQuadrilaterals();
    if (quadrilaterals.empty())
    {
        return false;
    }

    QRectF boundingRectangle = highlightArea.getPath().boundingRect();
    if (!boundingRectangle.isValid() || boundingRectangle.isEmpty())
    {
        boundingRectangle = annotation->getRectangle();
    }

    if (!boundingRectangle.isValid() || boundingRectangle.isEmpty())
    {
        return false;
    }

    QColor color = getAnnotationDrawColor(annotation->getColor(), annotation->getStrokeOpacity());
    if (!color.isValid())
    {
        color = QColor(Qt::yellow);
    }

    const PDFReal strokeOpacity = qBound<PDFReal>(0.0, annotation->getStrokeOpacity(), 1.0);
    const PDFReal fillOpacity = qBound<PDFReal>(0.0, annotation->getFillOpacity(), 1.0);

    BlendMode blendMode = annotation->getBlendMode();
    const PDFDictionary* annotationDictionary = getDictionaryFromObject(getObjectByReference(annotationReference));
    const bool hasExplicitBlendMode = annotationDictionary && annotationDictionary->hasKey("BM");
    if (!hasExplicitBlendMode &&
        (blendMode == BlendMode::Normal || blendMode == BlendMode::Compatible || blendMode == BlendMode::Invalid))
    {
        blendMode = BlendMode::Multiply;
    }

    const QByteArray blendModeName = getBlendModeNameForAppearance(blendMode);

    QByteArray content;
    content.reserve(int(quadrilaterals.size()) * 96 + 64);
    content.append("q\n");
    content.append("/GS0 gs\n");
    content.append(formatPDFReal(color.redF()));
    content.append(' ');
    content.append(formatPDFReal(color.greenF()));
    content.append(' ');
    content.append(formatPDFReal(color.blueF()));
    content.append(" rg\n");
    for (const PDFAnnotationQuadrilaterals::Quadrilateral& quadrilateral : quadrilaterals)
    {
        appendHighlightQuadrilateralPath(content, quadrilateral);
    }
    content.append("Q\n");

    PDFObjectFactory extGStateFactory;
    extGStateFactory.beginDictionary();
    extGStateFactory.beginDictionaryItem("Type");
    extGStateFactory << WrapName("ExtGState");
    extGStateFactory.endDictionaryItem();
    extGStateFactory.beginDictionaryItem("CA");
    extGStateFactory << strokeOpacity;
    extGStateFactory.endDictionaryItem();
    extGStateFactory.beginDictionaryItem("ca");
    extGStateFactory << fillOpacity;
    extGStateFactory.endDictionaryItem();
    extGStateFactory.beginDictionaryItem("BM");
    extGStateFactory << WrapName(blendModeName);
    extGStateFactory.endDictionaryItem();
    extGStateFactory.endDictionary();
    const PDFObjectReference extGStateReference = addObject(extGStateFactory.takeObject());

    PDFObjectFactory resourcesFactory;
    resourcesFactory.beginDictionary();
    resourcesFactory.beginDictionaryItem("ExtGState");
    resourcesFactory.beginDictionary();
    resourcesFactory.beginDictionaryItem("GS0");
    resourcesFactory << extGStateReference;
    resourcesFactory.endDictionaryItem();
    resourcesFactory.endDictionary();
    resourcesFactory.endDictionaryItem();
    resourcesFactory.endDictionary();
    PDFObject resourcesObject = resourcesFactory.takeObject();

    PDFObjectFactory formDictionaryFactory;
    formDictionaryFactory.beginDictionary();
    formDictionaryFactory.beginDictionaryItem("Type");
    formDictionaryFactory << WrapName("XObject");
    formDictionaryFactory.endDictionaryItem();
    formDictionaryFactory.beginDictionaryItem("Subtype");
    formDictionaryFactory << WrapName("Form");
    formDictionaryFactory.endDictionaryItem();
    formDictionaryFactory.beginDictionaryItem("BBox");
    formDictionaryFactory << boundingRectangle;
    formDictionaryFactory.endDictionaryItem();
    formDictionaryFactory.beginDictionaryItem("Resources");
    formDictionaryFactory << resourcesObject;
    formDictionaryFactory.endDictionaryItem();
    formDictionaryFactory.endDictionary();

    PDFObject formDictionaryObject = formDictionaryFactory.takeObject();
    const PDFDictionary* formDictionary = formDictionaryObject.getDictionary();
    if (!formDictionary)
    {
        return false;
    }

    PDFObject formObject = PDFObject::createStream(PDFStream(PDFDictionaryBuilder(*formDictionary), qMove(content)));
    const PDFObjectReference formReference = addObject(qMove(formObject));

    PDFObjectFactory annotationFactory;
    annotationFactory.beginDictionary();
    annotationFactory.beginDictionaryItem("BM");
    annotationFactory << WrapName(blendModeName);
    annotationFactory.endDictionaryItem();
    annotationFactory.beginDictionaryItem("CA");
    annotationFactory << strokeOpacity;
    annotationFactory.endDictionaryItem();
    annotationFactory.beginDictionaryItem("ca");
    annotationFactory << fillOpacity;
    annotationFactory.endDictionaryItem();
    annotationFactory.beginDictionaryItem("Rect");
    annotationFactory << boundingRectangle;
    annotationFactory.endDictionaryItem();
    annotationFactory.beginDictionaryItem("AP");
    annotationFactory.beginDictionary();
    annotationFactory.beginDictionaryItem("N");
    annotationFactory << formReference;
    annotationFactory.endDictionaryItem();
    annotationFactory.endDictionary();
    annotationFactory.endDictionaryItem();
    annotationFactory.endDictionary();

    mergeTo(annotationReference, annotationFactory.takeObject());
    return true;
}

PDFObjectReference PDFDocumentBuilder::addObject(PDFObject object)
{
    return m_storage.addObject(PDFObjectManipulator::removeNullObjects(object));
}

void PDFDocumentBuilder::mergeTo(PDFObjectReference reference, PDFObject object)
{
    m_storage.setObject(reference, PDFObjectManipulator::merge(m_storage.getObject(reference), qMove(object), PDFObjectManipulator::RemoveNullObjects));
}

void PDFDocumentBuilder::setObject(PDFObjectReference reference, PDFObject object)
{
    m_storage.setObject(reference, qMove(object));
}

std::vector<PDFObjectReference> PDFDocumentBuilder::createDocumentParts(const std::vector<size_t>& parts)
{
    std::vector<PDFObjectReference> documentParts;

    PDFObjectReference root = createDocumentPartRoot();
    std::vector<PDFObjectReference> pages = getPages();

    PDFObjectFactory objectFactory;
    objectFactory.beginDictionary();
    objectFactory.beginDictionaryItem("DParts");
    objectFactory.beginArray();

    documentParts.reserve(parts.size());

    size_t start = 0;
    for (std::size_t count : parts)
    {
        if (count == 0)
        {
            continue;
        }

        auto itStart = std::next(pages.cbegin(), start);
        auto itEnd = std::next(itStart, count);

        PDFObjectReference item = createDocumentPartItem(*itStart, *std::prev(itEnd), root);
        for (auto it = itStart; it != itEnd; ++it)
        {
            setPageDocumentPart(*it, item);
        }

        documentParts.push_back(item);

        objectFactory.beginArray();
        objectFactory << item;
        objectFactory.endArray();

        start += count;
    }

    objectFactory.endArray();
    objectFactory.endDictionaryItem();
    objectFactory.endDictionary();

    mergeTo(root, objectFactory.takeObject());
    return documentParts;
}

void PDFDocumentBuilder::mergeNames(PDFObjectReference a, PDFObjectReference b)
{
    PDFObject aObject = getObjectByReference(a);

    // First object is null, do nothing
    if (aObject.isNull())
    {
        setObject(a, getObjectByReference(b));
        return;
    }

    // Jakub Melka: otherwise we must merge names tree
    PDFObject bObject = getObjectByReference(b);
    const PDFDictionary* aDict = getDictionaryFromObject(aObject);
    const PDFDictionary* bDict = getDictionaryFromObject(bObject);

    PDFDictionaryBuilder aDictDummy;
    PDFDictionaryBuilder bDictDummy;

    if (!aDict)
    {
        aDict = aDictDummy.getDictionary();
    }

    if (!bDict)
    {
        bDict = bDictDummy.getDictionary();
    }

    // Store keys
    std::set<QByteArray> keys;
    for (size_t i = 0; i < aDict->getCount(); ++i)
    {
        keys.insert(aDict->getKey(i).getString());
    }
    for (size_t i = 0; i < bDict->getCount(); ++i)
    {
        keys.insert(bDict->getKey(i).getString());
    }

    PDFObjectFactory factory;
    factory.beginDictionary();

    for (const QByteArray& key : keys)
    {
        auto getObject = [](const PDFObjectStorage*, const PDFObject& object) { return object; };
        auto aMap = PDFNameTreeLoader<PDFObject>::parse(&m_storage, aDict->get(key), getObject);
        auto bMap = PDFNameTreeLoader<PDFObject>::parse(&m_storage, bDict->get(key), getObject);
        aMap.merge(qMove(bMap));

        if (aMap.empty())
        {
            continue;
        }

        factory.beginDictionaryItem(key);
        factory.beginDictionary();

        factory.beginDictionaryItem("Names");
        factory.beginArray();

        for (const auto& item : aMap)
        {
            factory << WrapName(item.first);
            factory << item.second;
        }

        factory.endArray();
        factory.endDictionaryItem();

        factory.beginDictionaryItem("Limits");
        factory.beginArray();

        factory << WrapName((*aMap.begin()).first);
        factory << WrapName((*aMap.rbegin()).first);

        factory.endArray();
        factory.endDictionaryItem();

        factory.endDictionary();
        factory.endDictionaryItem();
    }

    factory.endDictionary();
    setObject(a, factory.takeObject());
}

void PDFDocumentBuilder::appendTo(PDFObjectReference reference, PDFObject object)
{
    m_storage.setObject(reference, PDFObjectManipulator::merge(m_storage.getObject(reference), qMove(object), PDFObjectManipulator::ConcatenateArrays));
}

QRectF PDFDocumentBuilder::getPopupWindowRect(const QRectF& rectangle) const
{
    QRectF rect = rectangle.translated(rectangle.width() * 1.25, 0);
    rect.setSize(QSizeF(100, 100));
    return rect;
}

QString PDFDocumentBuilder::getProducerString() const
{
    return PDF_LIBRARY_NAME;
}

PDFObjectReference PDFDocumentBuilder::getPageTreeRoot() const
{
    if (const PDFDictionary* trailerDictionary = getDictionaryFromObject(m_storage.getTrailerDictionary()))
    {
        if (const PDFDictionary* catalogDictionary = getDictionaryFromObject(trailerDictionary->get("Root")))
        {
            PDFObject pagesRoot = catalogDictionary->get("Pages");
            if (pagesRoot.isReference())
            {
                return pagesRoot.getReference();
            }
        }
    }

    return PDFObjectReference();
}

PDFInteger PDFDocumentBuilder::getPageTreeRootChildCount() const
{
    if (const PDFDictionary* pageTreeRootDictionary = getDictionaryFromObject(getObjectByReference(getPageTreeRoot())))
    {
        PDFObject childCountObject = getObject(pageTreeRootDictionary->get("Count"));
        if (childCountObject.isInt())
        {
            return childCountObject.getInteger();
        }
    }

    return 0;
}

PDFObjectReference PDFDocumentBuilder::getDocumentInfo() const
{
    if (const PDFDictionary* trailerDictionary = getDictionaryFromObject(m_storage.getTrailerDictionary()))
    {
        PDFObject object = trailerDictionary->get("Info");
        if (object.isReference())
        {
            return object.getReference();
        }
    }

    return PDFObjectReference();
}

void PDFDocumentBuilder::copyAnnotation(PDFObjectReference pageReference, PDFObjectReference annotationReference)
{
    PDFObjectReference copiedAnnotation = addObject(getObjectByReference(annotationReference));

    PDFObjectFactory factory;
    factory.beginDictionary();
    factory.beginDictionaryItem("P");
    factory << pageReference;
    factory.endDictionaryItem();
    factory.beginDictionaryItem("Popup");
    factory << PDFObject();
    factory.endDictionaryItem();
    factory.beginDictionaryItem("IRT");
    factory << PDFObject();
    factory.endDictionaryItem();
    factory.endDictionary();

    mergeTo(copiedAnnotation, factory.takeObject());

    factory.beginDictionary();
    factory.beginDictionaryItem("Annots");
    factory.beginArray();
    factory << copiedAnnotation;
    factory.endArray();
    factory.endDictionaryItem();
    factory.endDictionary();
    PDFObject pageAnnots = factory.takeObject();
    appendTo(pageReference, pageAnnots);
}

void PDFDocumentBuilder::setSecurityHandler(PDFSecurityHandlerPointer handler)
{
    if (!handler)
    {
        handler.reset(new PDFNoneSecurityHandler());
    }

    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Encrypt");

    PDFObject encryptionDictionaryObject = handler->createEncryptionDictionaryObject();
    Q_ASSERT(!encryptionDictionaryObject.isReference());

    if (!encryptionDictionaryObject.isNull())
    {
        encryptionDictionaryObject = PDFObject::createReference(addObject(encryptionDictionaryObject));
    }

    objectBuilder << encryptionDictionaryObject;

    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedTrailerDictionary = objectBuilder.takeObject();
    m_storage.updateTrailerDictionary(qMove(updatedTrailerDictionary));

    m_storage.setSecurityHandler(qMove(handler));
}

PDFObjectReference PDFDocumentBuilder::getCatalogReference() const
{
    if (const PDFDictionary* trailerDictionary = getDictionaryFromObject(m_storage.getTrailerDictionary()))
    {
        PDFObject object = trailerDictionary->get("Root");
        if (object.isReference())
        {
            return object.getReference();
        }
    }

    return PDFObjectReference();
}

void PDFDocumentBuilder::removeAnnotation(PDFObjectReference page, PDFObjectReference annotation)
{
    PDFDocumentDataLoaderDecorator loader(&m_storage);

    std::vector<PDFObjectReference> annots;
    if (const PDFDictionary* pageDictionary = m_storage.getDictionaryFromObject(m_storage.getObjectByReference(page)))
    {
        annots = loader.readReferenceArrayFromDictionary(pageDictionary, "Annots");
    }

    // Jakub Melka: a markup annotation can own other annotations - a popup annotation
    // (the /Popup entry) and the annotations, which are replies to it (their /IRT entry
    // points back to it). All of them are stored as separate annotations in the page's
    // annotation array and all of them must be removed together with their owner,
    // otherwise orphaned annotations referencing a non-existing annotation would remain
    // in the document. A reply can own a popup and further replies, so the owned
    // annotations are collected transitively.
    std::set<PDFObjectReference> removedAnnotations = { annotation };

    bool isModified = true;
    while (isModified)
    {
        isModified = false;

        for (PDFObjectReference currentAnnotation : annots)
        {
            if (removedAnnotations.count(currentAnnotation))
            {
                continue;
            }

            const PDFDictionary* dictionary = m_storage.getDictionaryFromObject(m_storage.getObjectByReference(currentAnnotation));
            if (!dictionary)
            {
                continue;
            }

            const PDFObject& inReplyTo = dictionary->get("IRT");
            if (inReplyTo.isReference() && removedAnnotations.count(inReplyTo.getReference()))
            {
                removedAnnotations.insert(currentAnnotation);
                isModified = true;
            }
        }

        // Popup annotations are usually not a part of the annotation array of the page,
        // so they are collected from the owning annotations, not from the array.
        for (PDFObjectReference currentAnnotation : std::vector<PDFObjectReference>(removedAnnotations.cbegin(), removedAnnotations.cend()))
        {
            const PDFDictionary* dictionary = m_storage.getDictionaryFromObject(m_storage.getObjectByReference(currentAnnotation));
            if (!dictionary)
            {
                continue;
            }

            const PDFObject& popupObject = dictionary->get("Popup");
            if (popupObject.isReference() && !removedAnnotations.count(popupObject.getReference()))
            {
                removedAnnotations.insert(popupObject.getReference());
                isModified = true;
            }
        }
    }

    if (!annots.empty())
    {
        auto isRemoved = [&removedAnnotations](PDFObjectReference reference)
        {
            return removedAnnotations.count(reference) > 0;
        };
        annots.erase(std::remove_if(annots.begin(), annots.end(), isRemoved), annots.end());

        PDFObjectFactory factory;
        factory.beginDictionary();
        factory.beginDictionaryItem("Annots");
        if (!annots.empty())
        {
            factory << annots;
        }
        else
        {
            factory << PDFObject();
        }
        factory.endDictionaryItem();
        factory.endDictionary();

        mergeTo(page, factory.takeObject());
    }

    for (PDFObjectReference removedAnnotation : removedAnnotations)
    {
        setObject(removedAnnotation, PDFObject());
    }
}

void PDFDocumentBuilder::updateDocumentInfo(PDFObject info)
{
    PDFObjectReference infoReference = getDocumentInfo();
    if (!infoReference.isValid())
    {
        PDFObjectFactory objectFactory;
        objectFactory.beginDictionary();
        objectFactory.endDictionary();
        infoReference = addObject(objectFactory.takeObject());

        // Update the trailer dictionary
        objectFactory.beginDictionary();
        objectFactory.beginDictionaryItem("Info");
        objectFactory << infoReference;
        objectFactory.endDictionaryItem();
        objectFactory.endDictionary();
        m_storage.updateTrailerDictionary(objectFactory.takeObject());
    }

    mergeTo(infoReference, info);
}

void PDFDocumentBuilder::setDocumentInfo(PDFObjectReference infoReference)
{
    // Update the trailer dictionary
    PDFObjectFactory objectFactory;
    objectFactory.beginDictionary();
    objectFactory.beginDictionaryItem("Info");
    objectFactory << infoReference;
    objectFactory.endDictionaryItem();
    objectFactory.endDictionary();
    m_storage.updateTrailerDictionary(objectFactory.takeObject());
}

void PDFDocumentBuilder::setCatalogMetadata(QByteArray metadataXML)
{
    const PDFInteger metadataLength = metadataXML.size();

    PDFObjectReference metadataReference;
    const PDFObject& catalogObject = getObjectByReference(getCatalogReference());
    if (const PDFDictionary* catalogDictionary = getDictionaryFromObject(catalogObject))
    {
        const PDFObject& metadataObject = catalogDictionary->get("Metadata");
        if (metadataObject.isReference())
        {
            metadataReference = metadataObject.getReference();
        }
    }

    PDFDictionaryBuilder metadataDictionary;
    metadataDictionary.addEntry(PDFInplaceOrMemoryString("Type"), PDFObject::createName("Metadata"));
    metadataDictionary.addEntry(PDFInplaceOrMemoryString("Subtype"), PDFObject::createName("XML"));
    metadataDictionary.addEntry(PDFInplaceOrMemoryString("Length"), PDFObject::createInteger(metadataLength));

    PDFObject metadataStream = PDFObject::createStream(PDFStream(qMove(metadataDictionary), qMove(metadataXML)));
    if (metadataReference.isValid())
    {
        setObject(metadataReference, qMove(metadataStream));
    }
    else
    {
        metadataReference = addObject(qMove(metadataStream));
    }

    PDFObjectFactory objectBuilder;
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Metadata");
    objectBuilder << metadataReference;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    mergeTo(getCatalogReference(), objectBuilder.takeObject());
}

QRectF PDFDocumentBuilder::getPolygonsBoundingRect(const Polygons& polygons) const
{
    QRectF rect;

    for (const QPolygonF& polygon : polygons)
    {
        rect = rect.united(polygon.boundingRect());
    }

    return rect;
}

PDFObjectReference PDFDocumentBuilder::createOutlineItem(const PDFOutlineItem* root, bool writeOutlineData)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();

    if (writeOutlineData)
    {
        // Title
        objectBuilder.beginDictionaryItem("Title");
        objectBuilder << root->getTitle();
        objectBuilder.endDictionaryItem();

        // Destination
        const PDFActionGoTo* actionGoTo = dynamic_cast<const PDFActionGoTo*>(root->getAction());
        if (actionGoTo)
        {
            objectBuilder.beginDictionaryItem("Dest");
            objectBuilder << actionGoTo->getDestination();
            objectBuilder.endDictionaryItem();
        }
        const PDFActionGoToDp* actionGoToDp = dynamic_cast<const PDFActionGoToDp*>(root->getAction());
        if (actionGoToDp)
        {
            objectBuilder.beginDictionaryItem("A");

            objectBuilder.beginDictionary();
            objectBuilder.beginDictionaryItem("S");
            objectBuilder << WrapName("GoToDp");
            objectBuilder.endDictionaryItem();
            objectBuilder.beginDictionaryItem("Dp");
            objectBuilder << actionGoToDp->getDocumentPart();
            objectBuilder.endDictionaryItem();
            objectBuilder.endDictionary();

            objectBuilder.endDictionaryItem();
        }

        // Color
        if (root->getTextColor().isValid() && root->getTextColor() != Qt::black)
        {
            objectBuilder.beginDictionaryItem("C");
            objectBuilder << root->getTextColor();
            objectBuilder.endDictionaryItem();
        }

        // Flags
        PDFInteger flags = 0;
        if (root->isFontItalics())
        {
            flags += 1;
        }
        if (root->isFontBold())
        {
            flags += 2;
        }

        if (flags > 0)
        {
            objectBuilder.beginDictionaryItem("F");
            objectBuilder << flags;
            objectBuilder.endDictionaryItem();
        }
    }

    // Create descendands
    std::vector<PDFObjectReference> children;
    children.reserve(root->getChildCount());
    for (size_t i = 0; i < root->getChildCount(); ++i)
    {
        children.push_back(createOutlineItem(root->getChild(i), true));
    }

    if (!children.empty())
    {
        // First/Last pointers
        objectBuilder.beginDictionaryItem("First");
        objectBuilder << children.front();
        objectBuilder.endDictionaryItem();
        objectBuilder.beginDictionaryItem("Last");
        objectBuilder << children.back();
        objectBuilder.endDictionaryItem();
    }

    size_t totalCount = root->getTotalCount();
    if (totalCount > 0)
    {
        objectBuilder.beginDictionaryItem("Count");
        objectBuilder << PDFInteger(totalCount);
        objectBuilder.endDictionaryItem();
    }

    objectBuilder.endDictionary();
    PDFObjectReference parentReference = addObject(objectBuilder.takeObject());

    for (size_t i = 0; i < children.size(); ++i)
    {
        PDFObjectFactory fixPointersObjectBuilder;
        fixPointersObjectBuilder.beginDictionary();

        fixPointersObjectBuilder.beginDictionaryItem("Parent");
        fixPointersObjectBuilder << parentReference;
        fixPointersObjectBuilder.endDictionaryItem();

        if (i > 0)
        {
            fixPointersObjectBuilder.beginDictionaryItem("Prev");
            fixPointersObjectBuilder << children[i - 1];
            fixPointersObjectBuilder.endDictionaryItem();
        }

        if (i + 1 < children.size())
        {
            fixPointersObjectBuilder.beginDictionaryItem("Next");
            fixPointersObjectBuilder << children[i + 1];
            fixPointersObjectBuilder.endDictionaryItem();
        }

        fixPointersObjectBuilder.endDictionary();
        mergeTo(children[i], fixPointersObjectBuilder.takeObject());
    }

    return parentReference;
}

void PDFDocumentBuilder::flattenPageTree()
{
    PDFObjectReference pageTreeRoot = getPageTreeRoot();
    PDFObject pageTree = PDFObject::createReference(pageTreeRoot);
    std::vector<PDFPage> pages = PDFPage::parse(&m_storage, pageTree);
    std::vector<PDFObjectReference> pageReferences;

    // First, fill inheritable attributes to pages and correct parent
    for (const PDFPage& page : pages)
    {
        PDFObjectFactory objectBuilder;

        objectBuilder.beginDictionary();

        objectBuilder.beginDictionaryItem("Parent");
        objectBuilder << pageTreeRoot;
        objectBuilder.endDictionaryItem();

        objectBuilder.beginDictionaryItem("MediaBox");
        objectBuilder << page.getMediaBox();
        objectBuilder.endDictionaryItem();

        if (page.getCropBox().isValid())
        {
            objectBuilder.beginDictionaryItem("CropBox");
            objectBuilder << page.getCropBox();
            objectBuilder.endDictionaryItem();
        }

        if (!page.getResources().isNull())
        {
            objectBuilder.beginDictionaryItem("Resources");
            objectBuilder << page.getResources();
            objectBuilder.endDictionaryItem();
        }

        if (page.getPageRotation() != PageRotation::None)
        {
            PDFInteger angle = 0;
            switch (page.getPageRotation())
            {
                case PageRotation::Rotate90:
                    angle = 90;
                    break;

                case PageRotation::Rotate180:
                    angle = 180;
                    break;

                case PageRotation::Rotate270:
                    angle = 270;
                    break;

                default:
                    break;
            }

            objectBuilder.beginDictionaryItem("Rotate");
            objectBuilder << angle;
            objectBuilder.endDictionaryItem();
        }

        objectBuilder.endDictionary();
        mergeTo(page.getPageReference(), objectBuilder.takeObject());
        pageReferences.push_back(page.getPageReference());
    }

    setPages(pageReferences);
}

void PDFDocumentBuilder::setPages(const std::vector<PDFObjectReference>& pageReferences)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();

    objectBuilder.beginDictionaryItem("Kids");
    objectBuilder.beginArray();
    for (const PDFObjectReference& pageReference : pageReferences)
    {
        objectBuilder << pageReference;
    }
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();

    objectBuilder.beginDictionaryItem("Count");
    objectBuilder << PDFInteger(pageReferences.size());
    objectBuilder.endDictionaryItem();

    objectBuilder.endDictionary();

    mergeTo(getPageTreeRoot(), objectBuilder.takeObject());
}

std::vector<PDFObjectReference> PDFDocumentBuilder::getPages() const
{
    std::vector<PDFObjectReference> result;

    if (const PDFDictionary* pageTreeRoot = m_storage.getDictionaryFromObject(m_storage.getObject(getPageTreeRoot())))
    {
        PDFDocumentDataLoaderDecorator loader(&m_storage);
        result = loader.readReferenceArrayFromDictionary(pageTreeRoot, "Kids");
    }

    return result;
}

void PDFDocumentBuilder::setOutline(const PDFOutlineItem* root)
{
    setOutline(createOutlineItem(root, false));
}

std::vector<PDFObject> PDFDocumentBuilder::copyFrom(const std::vector<PDFObject>& objects, const PDFObjectStorage& storage, bool createReferences)
{
    // 1) Collect all references, which we must copy. If object is referenced, then
    //    we must also collect references of referenced object.
    std::set<PDFObjectReference> references = PDFObjectUtils::getReferences(objects, storage);

    // 2) Make room for new objects, together with mapping
    std::map<PDFObjectReference, PDFObjectReference> referenceMapping;
    for (const PDFObjectReference& reference : references)
    {
        referenceMapping[reference] = addObject(PDFObject::createNull());
    }

    // 3) Copy objects from other object to this one
    for (const PDFObjectReference& sourceReference : references)
    {
        const PDFObjectReference targetReference = referenceMapping.at(sourceReference);
        m_storage.setObject(targetReference, PDFObjectUtils::replaceReferences(storage.getObject(sourceReference), referenceMapping));
    }

    std::vector<PDFObject> result;
    result.reserve(objects.size());

    for (const PDFObject& object : objects)
    {
        if (object.isReference())
        {
            result.push_back(PDFObject::createReference(referenceMapping.at(object.getReference())));
        }
        else
        {
            PDFObject replacedObject = PDFObjectUtils::replaceReferences(object, referenceMapping);

            if (createReferences)
            {
                result.push_back(PDFObject::createReference(addObject(qMove(replacedObject))));
            }
            else
            {
                result.emplace_back(qMove(replacedObject));
            }
        }
    }

    return result;
}

std::vector<PDFObject> PDFDocumentBuilder::createObjectsFromReferences(const std::vector<PDFObjectReference>& references)
{
    std::vector<PDFObject> result;
    std::transform(references.cbegin(), references.cend(), std::back_inserter(result), [](const PDFObjectReference& reference) { return PDFObject::createReference(reference); });
    return result;
}

std::vector<PDFObjectReference> PDFDocumentBuilder::createReferencesFromObjects(const std::vector<PDFObject>& objects)
{
    std::vector<PDFObjectReference> result;
    std::transform(objects.cbegin(), objects.cend(), std::back_inserter(result), [](const PDFObject& object) { Q_ASSERT(object.isReference()); return object.getReference(); });
    return result;
}

const PDFFormManager* PDFDocumentBuilder::getFormManager() const
{
    return m_formManager;
}

void PDFDocumentBuilder::setFormManager(const PDFFormManager* formManager)
{
    m_formManager = formManager;
}

PDFContentStreamBuilder::PDFContentStreamBuilder(QSizeF size, CoordinateSystem coordinateSystem) :
    m_size(size),
    m_coordinateSystem(coordinateSystem),
    m_buffer(nullptr),
    m_pdfWriter(nullptr),
    m_painter(nullptr)
{

}

PDFContentStreamBuilder::~PDFContentStreamBuilder()
{
    Q_ASSERT(!m_buffer);
    Q_ASSERT(!m_pdfWriter);
    Q_ASSERT(!m_painter);
}

QPainter* PDFContentStreamBuilder::begin()
{
    Q_ASSERT(!m_buffer);
    Q_ASSERT(!m_pdfWriter);
    Q_ASSERT(!m_painter);

    m_buffer = new QBuffer();
    m_buffer->open(QBuffer::ReadWrite);

    m_pdfWriter = new QPdfWriter(m_buffer);
    m_pdfWriter->setPdfVersion(QPdfWriter::PdfVersion_1_6);
    m_pdfWriter->setPageSize(QPageSize(m_size, QPageSize::Point));
    m_pdfWriter->setResolution(72);
    m_pdfWriter->setPageMargins(QMarginsF());

    m_painter = new QPainter(m_pdfWriter);

    if (m_coordinateSystem == CoordinateSystem::PDF)
    {
        m_painter->translate(0, m_size.height());
        m_painter->scale(1.0, -1.0);
    }

    return m_painter;
}

PDFContentStreamBuilder::ContentStream PDFContentStreamBuilder::end(QPainter* painter)
{
    ContentStream result;
    Q_ASSERT(m_painter == painter);

    m_painter->end();
    delete m_painter;
    m_painter = nullptr;

    delete m_pdfWriter;
    m_pdfWriter = nullptr;

    QByteArray bufferData = m_buffer->buffer();
    m_buffer->close();
    delete m_buffer;
    m_buffer = nullptr;

    PDFDocumentReader reader(nullptr, nullptr, false, false);
    result.document = reader.readFromBuffer(bufferData);

    if (result.document.getCatalog()->getPageCount() > 0)
    {
        const PDFPage* page = result.document.getCatalog()->getPage(0);
        result.pageObject = page->getPageReference();
        result.resources = page->getResources();
        result.contents = page->getContents();
    }

    return result;
}

PDFDocumentModifier::PDFDocumentModifier(const PDFDocument* originalDocument) :
    m_originalDocument(originalDocument),
    m_builder(originalDocument)
{

}

bool PDFDocumentModifier::finalize()
{
    PDFDocument document = m_builder.build();
    if (document != *m_originalDocument)
    {
        m_modifiedDocument.reset(new PDFDocument(qMove(document)));
        return true;
    }

    return false;
}

PDFObjectReference PDFDocumentBuilder::createBlendModeAppearanceStream(PDFObjectReference formReference, QRectF boundingBox, BlendMode blendMode)
{
    PDFObjectFactory factory;
    factory.beginDictionary();
    factory.beginDictionaryItem("Type");
    factory << WrapName("XObject");
    factory.endDictionaryItem();
    factory.beginDictionaryItem("Subtype");
    factory << WrapName("Form");
    factory.endDictionaryItem();
    factory.beginDictionaryItem("BBox");
    factory << boundingBox;
    factory.endDictionaryItem();
    factory.beginDictionaryItem("Resources");
    factory.beginDictionary();
    factory.beginDictionaryItem("ExtGState");
    factory.beginDictionary();
    factory.beginDictionaryItem("GS0");
    factory.beginDictionary();
    factory.beginDictionaryItem("Type");
    factory << WrapName("ExtGState");
    factory.endDictionaryItem();
    factory.beginDictionaryItem("BM");
    factory << WrapName(getBlendModeNameForAppearance(blendMode));
    factory.endDictionaryItem();
    factory.endDictionary();
    factory.endDictionaryItem();
    factory.endDictionary();
    factory.endDictionaryItem();
    factory.beginDictionaryItem("XObject");
    factory.beginDictionary();
    factory.beginDictionaryItem("Fm0");
    factory << formReference;
    factory.endDictionaryItem();
    factory.endDictionary();
    factory.endDictionaryItem();
    factory.endDictionary();
    factory.endDictionaryItem();
    factory.endDictionary();

    PDFObject formDictionaryObject = factory.takeObject();
    const PDFDictionary* formDictionary = formDictionaryObject.getDictionary();
    Q_ASSERT(formDictionary);

    QByteArray content("q\n/GS0 gs\n/Fm0 Do\nQ\n");
    return addObject(PDFObject::createStream(PDFStream(PDFDictionaryBuilder(*formDictionary), qMove(content))));
}

void PDFDocumentBuilder::setAnnotationBlendMode(PDFObjectReference annotation,
                                                BlendMode blendMode)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("BM");
    objectBuilder << WrapName(PDFBlendModeInfo::getBlendModeName(blendMode).toLatin1());
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject annotationObject = objectBuilder.takeObject();
    mergeTo(annotation, annotationObject);
}

void PDFDocumentBuilder::setAnnotationInteriorColor(PDFObjectReference annotation,
                                                    QColor color)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("IC");
    objectBuilder << WrapAnnotationColor(color);
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    mergeTo(annotation, objectBuilder.takeObject());
}

void PDFDocumentBuilder::setAnnotationLineStyle(PDFObjectReference annotation,
                                                PDFAnnotationBorder::LineStyle lineStyle)
{
    const PDFAnnotationPtr parsedAnnotation = PDFAnnotation::parse(&m_storage, annotation);
    if (!parsedAnnotation)
    {
        return;
    }

    const PDFReal width = parsedAnnotation->getBorder().isValid() ? parsedAnnotation->getBorder().getWidth() : 1.0;
    const std::vector<PDFReal> dashPattern = PDFAnnotationBorder::createDashPattern(lineStyle, width);

    PDFObjectFactory objectBuilder;
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("BS");
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("W");
    objectBuilder << width;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName(dashPattern.empty() ? "S" : "D");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("D");
    if (dashPattern.empty())
    {
        objectBuilder << PDFObject();
    }
    else
    {
        objectBuilder.beginArray();
        for (const PDFReal value : dashPattern)
        {
            objectBuilder << value;
        }
        objectBuilder.endArray();
    }
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    mergeTo(annotation, objectBuilder.takeObject());
    updateAnnotationAppearanceStreams(annotation);
}

void PDFDocumentBuilder::modifyOptionalContentProperties(const std::function<void(PDFDictionaryBuilder& properties, PDFDictionaryBuilder& configuration)>& modifier)
{
    const PDFDictionary* catalog = m_storage.getDictionaryFromObject(m_storage.getObjectByReference(getCatalogReference()));
    const PDFObject propertiesObject = catalog ? catalog->get("OCProperties") : PDFObject();
    const PDFDictionary* existingProperties = m_storage.getDictionaryFromObject(propertiesObject);
    PDFDictionaryBuilder properties = existingProperties ? PDFDictionaryBuilder(*existingProperties) : PDFDictionaryBuilder();

    const PDFObject configurationObject = properties.get("D");
    const PDFDictionary* existingConfiguration = m_storage.getDictionaryFromObject(configurationObject);
    PDFDictionaryBuilder configuration = existingConfiguration ? PDFDictionaryBuilder(*existingConfiguration) : PDFDictionaryBuilder();

    modifier(properties, configuration);

    if (existingConfiguration && configurationObject.isReference())
    {
        setObject(configurationObject.getReference(), PDFObject::createDictionary(std::move(configuration)));
    }
    else
    {
        properties.setEntry(PDFInplaceOrMemoryString("D"), PDFObject::createDictionary(std::move(configuration)));
    }

    PDFObject updatedProperties = PDFObject::createDictionary(std::move(properties));
    if (existingProperties && propertiesObject.isReference())
    {
        setObject(propertiesObject.getReference(), std::move(updatedProperties));
    }
    else
    {
        setCatalogOptionalContentProperties(addObject(std::move(updatedProperties)));
    }
}

PDFObjectReference PDFDocumentBuilder::createOptionalContentGroup(const QString& name,
                                                                bool visible,
                                                                bool printed,
                                                                bool isOnTop)
{
    auto writeState = [](bool state) { return WrapName(state ? "ON" : "OFF"); };

    PDFObjectFactory objectBuilder;
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("OCG");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Name");
    objectBuilder << name;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Usage");
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("View");
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("ViewState");
    objectBuilder << writeState(visible);
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Print");
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("PrintState");
    objectBuilder << writeState(printed);
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    const PDFObjectReference group = addObject(objectBuilder.takeObject());
    const PDFObject groupObject = PDFObject::createReference(group);

    auto appendToArray = [this](PDFDictionaryBuilder& dictionary, const char* key, const PDFObject& item)
    {
        const PDFObject arrayObject = m_storage.getObject(dictionary.get(key));
        PDFArrayBuilder array = arrayObject.isArray() ? PDFArrayBuilder(*arrayObject.getArray()) : PDFArrayBuilder();
        array.appendItem(item);
        dictionary.setEntry(PDFInplaceOrMemoryString(key), PDFObject::createArray(std::move(array)));
    };

    modifyOptionalContentProperties([&](PDFDictionaryBuilder& properties, PDFDictionaryBuilder& configuration)
    {
        appendToArray(properties, "OCGs", groupObject);

        // The new layer is at the top (or the bottom) of the list shown to the user (Order), it
        // is hidden if needed (OFF), and the view and print usages are applied automatically (AS)
        const PDFObject orderObject = m_storage.getObject(configuration.get("Order"));
        PDFArrayBuilder order;
        if (isOnTop)
        {
            order.appendItem(groupObject);
        }
        if (const PDFArray* existingOrder = orderObject.isArray() ? orderObject.getArray() : nullptr)
        {
            for (size_t i = 0; i < existingOrder->getCount(); ++i)
            {
                order.appendItem(existingOrder->getItem(i));
            }
        }
        if (!isOnTop)
        {
            order.appendItem(groupObject);
        }
        configuration.setEntry(PDFInplaceOrMemoryString("Order"), PDFObject::createArray(std::move(order)));

        if (!visible)
        {
            appendToArray(configuration, "OFF", groupObject);
        }

        PDFArrayBuilder automaticStates;
        bool hasViewEvent = false;
        bool hasPrintEvent = false;
        const PDFObject automaticStatesObject = m_storage.getObject(configuration.get("AS"));
        if (const PDFArray* existingAutomaticStates = automaticStatesObject.isArray() ? automaticStatesObject.getArray() : nullptr)
        {
            for (size_t i = 0; i < existingAutomaticStates->getCount(); ++i)
            {
                const PDFObject usageObject = existingAutomaticStates->getItem(i);
                const PDFDictionary* usage = m_storage.getDictionaryFromObject(usageObject);
                if (!usage)
                {
                    automaticStates.appendItem(usageObject);
                    continue;
                }

                const PDFObject event = m_storage.getObject(usage->get("Event"));
                const bool isView = event.isName() && event.getString() == "View";
                const bool isPrint = event.isName() && event.getString() == "Print";
                hasViewEvent = hasViewEvent || isView;
                hasPrintEvent = hasPrintEvent || isPrint;

                PDFDictionaryBuilder updatedUsage(*usage);
                if (isView || isPrint)
                {
                    appendToArray(updatedUsage, "OCGs", groupObject);
                }
                automaticStates.appendItem(PDFObject::createDictionary(std::move(updatedUsage)));
            }
        }

        auto appendAutomaticState = [&automaticStates, &groupObject](const char* event)
        {
            PDFArrayBuilder groups;
            groups.appendItem(groupObject);
            PDFArrayBuilder category;
            category.appendItem(PDFObject::createName(QByteArray(event)));
            PDFDictionaryBuilder usage;
            usage.setEntry(PDFInplaceOrMemoryString("Event"), PDFObject::createName(QByteArray(event)));
            usage.setEntry(PDFInplaceOrMemoryString("OCGs"), PDFObject::createArray(std::move(groups)));
            usage.setEntry(PDFInplaceOrMemoryString("Category"), PDFObject::createArray(std::move(category)));
            automaticStates.appendItem(PDFObject::createDictionary(std::move(usage)));
        };

        if (!hasViewEvent)
        {
            appendAutomaticState("View");
        }
        if (!hasPrintEvent)
        {
            appendAutomaticState("Print");
        }
        configuration.setEntry(PDFInplaceOrMemoryString("AS"), PDFObject::createArray(std::move(automaticStates)));
    });

    return group;
}

PDFObjectReference PDFDocumentBuilder::findOptionalContentGroup(const QString& name) const
{
    PDFDocumentDataLoaderDecorator loader(&m_storage);
    const PDFDictionary* catalog = m_storage.getDictionaryFromObject(m_storage.getObjectByReference(getCatalogReference()));
    const PDFDictionary* properties = catalog ? m_storage.getDictionaryFromObject(catalog->get("OCProperties")) : nullptr;
    if (!properties)
    {
        return PDFObjectReference();
    }

    for (const PDFObjectReference& group : loader.readReferenceArrayFromDictionary(properties, "OCGs"))
    {
        const PDFDictionary* groupDictionary = m_storage.getDictionaryFromObject(m_storage.getObjectByReference(group));
        if (groupDictionary && loader.readTextStringFromDictionary(groupDictionary, "Name", QString()) == name)
        {
            return group;
        }
    }

    return PDFObjectReference();
}

std::vector<PDFObjectReference> PDFDocumentBuilder::getOptionalContentGroupsInOrder() const
{
    PDFDocumentDataLoaderDecorator loader(&m_storage);
    const PDFDictionary* catalog = m_storage.getDictionaryFromObject(m_storage.getObjectByReference(getCatalogReference()));
    const PDFDictionary* properties = catalog ? m_storage.getDictionaryFromObject(catalog->get("OCProperties")) : nullptr;
    if (!properties)
    {
        return { };
    }

    const std::vector<PDFObjectReference> groups = loader.readReferenceArrayFromDictionary(properties, "OCGs");
    const std::set<PDFObjectReference> groupSet(groups.cbegin(), groups.cend());
    const PDFDictionary* configuration = m_storage.getDictionaryFromObject(properties->get("D"));

    // The list can contain groups of layers (nested arrays, a group can start with its name)
    std::vector<PDFObjectReference> result;
    std::set<PDFObjectReference> usedReferences;
    std::function<void(const PDFObject&)> addItems = [&](const PDFObject& object)
    {
        if (object.isReference())
        {
            const PDFObjectReference reference = object.getReference();
            if (groupSet.count(reference))
            {
                if (std::find(result.cbegin(), result.cend(), reference) == result.cend())
                {
                    result.push_back(reference);
                }
                return;
            }

            if (!usedReferences.insert(reference).second)
            {
                // Cyclic references
                return;
            }
        }

        const PDFObject dereferencedObject = m_storage.getObject(object);
        if (const PDFArray* array = dereferencedObject.isArray() ? dereferencedObject.getArray() : nullptr)
        {
            for (size_t i = 0; i < array->getCount(); ++i)
            {
                addItems(array->getItem(i));
            }
        }
    };

    if (configuration)
    {
        addItems(configuration->get("Order"));
    }

    for (const PDFObjectReference& group : groups)
    {
        if (std::find(result.cbegin(), result.cend(), group) == result.cend())
        {
            result.push_back(group);
        }
    }

    return result;
}

void PDFDocumentBuilder::setOptionalContentGroupName(PDFObjectReference optionalContentGroup, const QString& name)
{
    PDFObjectFactory objectBuilder;
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Name");
    objectBuilder << name;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    mergeTo(optionalContentGroup, objectBuilder.takeObject());
}

bool PDFDocumentBuilder::isOptionalContentGroupPrinted(PDFObjectReference optionalContentGroup) const
{
    const PDFDictionary* group = m_storage.getDictionaryFromObject(m_storage.getObjectByReference(optionalContentGroup));
    const PDFDictionary* usage = group ? m_storage.getDictionaryFromObject(group->get("Usage")) : nullptr;
    const PDFDictionary* print = usage ? m_storage.getDictionaryFromObject(usage->get("Print")) : nullptr;
    const PDFObject state = print ? m_storage.getObject(print->get("PrintState")) : PDFObject();
    return !(state.isName() && state.getString() == "OFF");
}

void PDFDocumentBuilder::setOptionalContentGroupPrinted(PDFObjectReference optionalContentGroup, bool printed)
{
    // The print state of the usage of the layer
    const PDFDictionary* group = m_storage.getDictionaryFromObject(m_storage.getObjectByReference(optionalContentGroup));
    if (!group)
    {
        return;
    }

    const PDFDictionary* existingUsage = m_storage.getDictionaryFromObject(group->get("Usage"));
    PDFDictionaryBuilder usage = existingUsage ? PDFDictionaryBuilder(*existingUsage) : PDFDictionaryBuilder();
    const PDFDictionary* existingPrint = m_storage.getDictionaryFromObject(usage.get("Print"));
    PDFDictionaryBuilder print = existingPrint ? PDFDictionaryBuilder(*existingPrint) : PDFDictionaryBuilder();
    print.setEntry(PDFInplaceOrMemoryString("PrintState"), PDFObject::createName(QByteArray(printed ? "ON" : "OFF")));
    usage.setEntry(PDFInplaceOrMemoryString("Print"), PDFObject::createDictionary(std::move(print)));
    PDFDictionaryBuilder updatedGroup(*group);
    updatedGroup.setEntry(PDFInplaceOrMemoryString("Usage"), PDFObject::createDictionary(std::move(usage)));
    setObject(optionalContentGroup, PDFObject::createDictionary(std::move(updatedGroup)));

    // The print usage is applied by the automatic states of the print event, the layer
    // is added to them (a layer of another application may not be there)
    const PDFObject groupObject = PDFObject::createReference(optionalContentGroup);
    modifyOptionalContentProperties([&](PDFDictionaryBuilder&, PDFDictionaryBuilder& configuration)
    {
        PDFArrayBuilder automaticStates;
        bool hasPrintEvent = false;
        const PDFObject automaticStatesObject = m_storage.getObject(configuration.get("AS"));
        if (const PDFArray* existingAutomaticStates = automaticStatesObject.isArray() ? automaticStatesObject.getArray() : nullptr)
        {
            for (size_t i = 0; i < existingAutomaticStates->getCount(); ++i)
            {
                const PDFObject usageObject = existingAutomaticStates->getItem(i);
                const PDFDictionary* usageApplication = m_storage.getDictionaryFromObject(usageObject);
                const PDFObject event = usageApplication ? m_storage.getObject(usageApplication->get("Event")) : PDFObject();
                if (!event.isName() || event.getString() != "Print")
                {
                    automaticStates.appendItem(usageObject);
                    continue;
                }

                hasPrintEvent = true;
                PDFDictionaryBuilder updatedUsage(*usageApplication);
                const PDFObject groupsObject = m_storage.getObject(updatedUsage.get("OCGs"));
                PDFArrayBuilder groups = groupsObject.isArray() ? PDFArrayBuilder(*groupsObject.getArray()) : PDFArrayBuilder();
                bool isInGroups = false;
                for (size_t j = 0; j < groups.getCount(); ++j)
                {
                    const PDFObject& item = groups.getItem(j);
                    isInGroups = isInGroups || (item.isReference() && item.getReference() == optionalContentGroup);
                }
                if (!isInGroups)
                {
                    groups.appendItem(groupObject);
                }
                updatedUsage.setEntry(PDFInplaceOrMemoryString("OCGs"), PDFObject::createArray(std::move(groups)));
                automaticStates.appendItem(PDFObject::createDictionary(std::move(updatedUsage)));
            }
        }

        if (!hasPrintEvent)
        {
            PDFArrayBuilder groups;
            groups.appendItem(groupObject);
            PDFArrayBuilder category;
            category.appendItem(PDFObject::createName(QByteArray("Print")));
            PDFDictionaryBuilder usageApplication;
            usageApplication.setEntry(PDFInplaceOrMemoryString("Event"), PDFObject::createName(QByteArray("Print")));
            usageApplication.setEntry(PDFInplaceOrMemoryString("OCGs"), PDFObject::createArray(std::move(groups)));
            usageApplication.setEntry(PDFInplaceOrMemoryString("Category"), PDFObject::createArray(std::move(category)));
            automaticStates.appendItem(PDFObject::createDictionary(std::move(usageApplication)));
        }

        configuration.setEntry(PDFInplaceOrMemoryString("AS"), PDFObject::createArray(std::move(automaticStates)));
    });
}

void PDFDocumentBuilder::removeOptionalContentGroup(PDFObjectReference optionalContentGroup)
{
    // Removes the layer from an array, the nested arrays too (groups of the list of
    // layers, radio button groups); a referenced nested array is written inline
    std::set<PDFObjectReference> usedReferences;
    std::function<PDFObject(const PDFObject&)> removeFromArray = [&](const PDFObject& object) -> PDFObject
    {
        if (object.isReference() && !usedReferences.insert(object.getReference()).second)
        {
            return object;
        }

        const PDFObject dereferencedObject = m_storage.getObject(object);
        const PDFArray* array = dereferencedObject.isArray() ? dereferencedObject.getArray() : nullptr;
        if (!array)
        {
            return object;
        }

        PDFArrayBuilder result;
        for (size_t i = 0; i < array->getCount(); ++i)
        {
            const PDFObject& item = array->getItem(i);
            if (item.isReference() && item.getReference() == optionalContentGroup)
            {
                continue;
            }
            result.appendItem(m_storage.getObject(item).isArray() ? removeFromArray(item) : item);
        }
        return PDFObject::createArray(std::move(result));
    };

    auto removeFromEntry = [&](PDFDictionaryBuilder& dictionary, const char* key)
    {
        if (!dictionary.get(key).isNull())
        {
            usedReferences.clear();
            dictionary.setEntry(PDFInplaceOrMemoryString(key), removeFromArray(dictionary.get(key)));
        }
    };

    modifyOptionalContentProperties([&](PDFDictionaryBuilder& properties, PDFDictionaryBuilder& configuration)
    {
        removeFromEntry(properties, "OCGs");
        for (const char* key : { "Order", "ON", "OFF", "Locked", "RBGroups" })
        {
            removeFromEntry(configuration, key);
        }

        const PDFObject automaticStatesObject = m_storage.getObject(configuration.get("AS"));
        if (const PDFArray* automaticStates = automaticStatesObject.isArray() ? automaticStatesObject.getArray() : nullptr)
        {
            PDFArrayBuilder updatedAutomaticStates;
            for (size_t i = 0; i < automaticStates->getCount(); ++i)
            {
                const PDFObject usageObject = automaticStates->getItem(i);
                if (const PDFDictionary* usage = m_storage.getDictionaryFromObject(usageObject))
                {
                    PDFDictionaryBuilder updatedUsage(*usage);
                    removeFromEntry(updatedUsage, "OCGs");
                    updatedAutomaticStates.appendItem(PDFObject::createDictionary(std::move(updatedUsage)));
                }
                else
                {
                    updatedAutomaticStates.appendItem(usageObject);
                }
            }
            configuration.setEntry(PDFInplaceOrMemoryString("AS"), PDFObject::createArray(std::move(updatedAutomaticStates)));
        }
    });
}

bool PDFDocumentBuilder::moveOptionalContentGroup(PDFObjectReference optionalContentGroup, int delta)
{
    const PDFDictionary* catalog = m_storage.getDictionaryFromObject(m_storage.getObjectByReference(getCatalogReference()));
    const PDFDictionary* properties = catalog ? m_storage.getDictionaryFromObject(catalog->get("OCProperties")) : nullptr;
    const PDFDictionary* configuration = properties ? m_storage.getDictionaryFromObject(properties->get("D")) : nullptr;
    if (!configuration || delta == 0)
    {
        return false;
    }

    // The layer is moved in the array (of the list, or of a group of the list), which contains it
    bool isMoved = false;
    std::set<PDFObjectReference> usedReferences;
    std::function<PDFObject(const PDFObject&)> move = [&](const PDFObject& object) -> PDFObject
    {
        if (object.isReference() && !usedReferences.insert(object.getReference()).second)
        {
            return object;
        }

        const PDFObject dereferencedObject = m_storage.getObject(object);
        const PDFArray* array = dereferencedObject.isArray() ? dereferencedObject.getArray() : nullptr;
        if (!array)
        {
            return object;
        }

        std::vector<PDFObject> items;
        items.reserve(array->getCount());
        for (size_t i = 0; i < array->getCount(); ++i)
        {
            items.push_back(array->getItem(i));
        }

        auto it = std::find_if(items.begin(), items.end(), [optionalContentGroup](const PDFObject& item) { return item.isReference() && item.getReference() == optionalContentGroup; });
        if (it != items.end())
        {
            // The first item of a group can be its name, it stays the first
            const int firstIndex = (!items.empty() && m_storage.getObject(items.front()).isString()) ? 1 : 0;
            const int index = int(std::distance(items.begin(), it));
            const int newIndex = index + delta;
            if (newIndex < firstIndex || newIndex >= int(items.size()))
            {
                return object;
            }

            PDFObject item = std::move(*it);
            items.erase(it);
            items.insert(items.begin() + newIndex, item);
            isMoved = true;
        }
        else
        {
            for (PDFObject& item : items)
            {
                if (!isMoved && m_storage.getObject(item).isArray())
                {
                    item = move(item);
                }
            }

            if (!isMoved)
            {
                return object;
            }
        }

        PDFArrayBuilder result;
        for (const PDFObject& item : items)
        {
            result.appendItem(item);
        }
        return PDFObject::createArray(std::move(result));
    };

    PDFObject order = move(configuration->get("Order"));
    if (!isMoved)
    {
        return false;
    }

    modifyOptionalContentProperties([&](PDFDictionaryBuilder&, PDFDictionaryBuilder& updatedConfiguration)
    {
        updatedConfiguration.setEntry(PDFInplaceOrMemoryString("Order"), std::move(order));
    });
    reorderAnnotationsByLayers();
    return true;
}

void PDFDocumentBuilder::reorderAnnotationsByLayers()
{
    // The top layer of the list is drawn last (above the other layers)
    const std::vector<PDFObjectReference> layers = getOptionalContentGroupsInOrder();
    std::map<PDFObjectReference, size_t> ranks;
    for (size_t i = 0; i < layers.size(); ++i)
    {
        ranks[layers[i]] = layers.size() - i;
    }

    PDFDocumentDataLoaderDecorator loader(&m_storage);
    for (const PDFObjectReference& page : getPages())
    {
        const PDFDictionary* pageDictionary = m_storage.getDictionaryFromObject(m_storage.getObjectByReference(page));
        if (!pageDictionary)
        {
            continue;
        }

        std::vector<PDFObjectReference> annotations = loader.readReferenceArrayFromDictionary(pageDictionary, "Annots");

        // The places of the annotations of the layers, the other annotations stay
        std::vector<size_t> places;
        std::vector<std::pair<size_t, PDFObjectReference>> layerAnnotations;
        for (size_t i = 0; i < annotations.size(); ++i)
        {
            const PDFDictionary* annotationDictionary = m_storage.getDictionaryFromObject(m_storage.getObjectByReference(annotations[i]));
            const PDFObject& optionalContent = annotationDictionary ? annotationDictionary->get("OC") : PDFObject();
            auto it = optionalContent.isReference() ? ranks.find(optionalContent.getReference()) : ranks.end();
            if (it != ranks.end())
            {
                places.push_back(i);
                layerAnnotations.emplace_back(it->second, annotations[i]);
            }
        }

        std::stable_sort(layerAnnotations.begin(), layerAnnotations.end(), [](const auto& left, const auto& right) { return left.first < right.first; });

        bool isChanged = false;
        for (size_t i = 0; i < places.size(); ++i)
        {
            isChanged = isChanged || annotations[places[i]] != layerAnnotations[i].second;
            annotations[places[i]] = layerAnnotations[i].second;
        }

        if (isChanged)
        {
            PDFObjectFactory factory;
            factory.beginDictionary();
            factory.beginDictionaryItem("Annots");
            factory << annotations;
            factory.endDictionaryItem();
            factory.endDictionary();
            mergeTo(page, factory.takeObject());
        }
    }
}

std::vector<std::pair<PDFObjectReference, PDFObjectReference>> PDFDocumentBuilder::getOptionalContentGroupAnnotations(PDFObjectReference optionalContentGroup) const
{
    std::vector<std::pair<PDFObjectReference, PDFObjectReference>> result;

    PDFDocumentDataLoaderDecorator loader(&m_storage);
    for (const PDFObjectReference& page : getPages())
    {
        const PDFDictionary* pageDictionary = m_storage.getDictionaryFromObject(m_storage.getObjectByReference(page));
        if (!pageDictionary)
        {
            continue;
        }

        for (const PDFObjectReference& annotation : loader.readReferenceArrayFromDictionary(pageDictionary, "Annots"))
        {
            const PDFDictionary* annotationDictionary = m_storage.getDictionaryFromObject(m_storage.getObjectByReference(annotation));
            const PDFObject& optionalContent = annotationDictionary ? annotationDictionary->get("OC") : PDFObject();
            if (optionalContent.isReference() && optionalContent.getReference() == optionalContentGroup)
            {
                result.emplace_back(page, annotation);
            }
        }
    }

    return result;
}

void PDFDocumentBuilder::setAnnotationOptionalContent(PDFObjectReference annotation,
                                                      PDFObjectReference optionalContentGroup)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("OC");
    if (optionalContentGroup.isValid())
    {
        objectBuilder << optionalContentGroup;
    }
    else
    {
        objectBuilder << PDFObject();
    }
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject annotationObject = objectBuilder.takeObject();
    mergeTo(annotation, annotationObject);
}

PDFObjectReference PDFDocumentBuilder::setAnnotationNoteLayer(PDFObjectReference annotation, PDFObjectReference activeLayer)
{
    // The active layer, when it is a layer of the document
    PDFObjectReference layer;
    if (activeLayer.isValid())
    {
        const std::vector<PDFObjectReference> layers = getOptionalContentGroupsInOrder();
        if (std::find(layers.cbegin(), layers.cend(), activeLayer) != layers.cend())
        {
            layer = activeLayer;
        }
    }

    if (!layer.isValid())
    {
        const QString name = QString::fromLatin1(NOTE_LAYER_NAME);
        layer = findOptionalContentGroup(name);
        if (!layer.isValid())
        {
            layer = createOptionalContentGroup(name);
        }
    }

    setAnnotationOptionalContent(annotation, layer);
    return layer;
}

/* The following code was generated by the CodeGenerator of PDF4QT (not part of inkpage), it is edited by hand */

PDFObjectReference PDFDocumentBuilder::appendPage(QRectF mediaBox)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Page");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Parent");
    objectBuilder << getPageTreeRoot();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionary();
    objectBuilder.endDictionary();
    objectBuilder.beginDictionaryItem("MediaBox");
    objectBuilder << mediaBox;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference pageReference = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Kids");
    objectBuilder << std::initializer_list<PDFObjectReference>{ pageReference };
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Count");
    objectBuilder << getPageTreeRootChildCount() + 1;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedTreeRoot = objectBuilder.takeObject();
    appendTo(getPageTreeRoot(), updatedTreeRoot);
    return pageReference;
}


PDFObjectReference PDFDocumentBuilder::createAcroForm(PDFObjectReferenceVector fields)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Fields");
    objectBuilder << fields;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("NeedAppearances");
    objectBuilder << false;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("SigFlags");
    objectBuilder << 0;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("XFA");
    objectBuilder << PDFObject();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference acroForm = addObject(objectBuilder.takeObject());
    setCatalogAcroForm(acroForm);
    return acroForm;
}


PDFObjectReference PDFDocumentBuilder::createActionGoTo(PDFDestination destination)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("GoTo");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("D");
    objectBuilder << destination;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionGoToDocumentPart(PDFObjectReference documentPart)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("GoToDp");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Dp");
    objectBuilder << documentPart;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionGoToEmbedded(PDFObjectReference fileSpecification,
                                                                PDFDestination destination,
                                                                bool newWindow)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("GoToE");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder << fileSpecification;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("D");
    objectBuilder << destination;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("NewWindow");
    objectBuilder << newWindow;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionGoToRemote(PDFObjectReference fileSpecification,
                                                              PDFDestination destination,
                                                              bool newWindow)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("GoToR");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder << fileSpecification;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("D");
    objectBuilder << destination;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("NewWindow");
    objectBuilder << newWindow;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionHide(PDFObjectReference annotation,
                                                        bool hide)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("Hide");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << annotation;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("H");
    objectBuilder << hide;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionHide(QString field,
                                                        bool hide)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("Hide");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << field;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("H");
    objectBuilder << hide;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionImportData(PDFObjectReference fileSpecification)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("ImportData");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder << fileSpecification;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionJavaScript(QString code)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("JavaScript");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("JS");
    objectBuilder << code;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionLaunch(PDFObjectReference fileSpecification,
                                                          bool newWindow)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("Launch");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder << fileSpecification;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("NewWindow");
    objectBuilder << newWindow;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionLaunchWin(QByteArray fileName,
                                                             QByteArray defaultDirectory,
                                                             QByteArray action,
                                                             QByteArray parameters,
                                                             bool newWindow)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("Launch");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Win");
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder << fileName;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("D");
    objectBuilder << defaultDirectory;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("O");
    objectBuilder << action;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << parameters;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("NewWindow");
    objectBuilder << newWindow;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionNamed(QByteArray name)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("Named");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("N");
    objectBuilder << WrapName(name);
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionNavigateFirstPage()
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("Named");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("N");
    objectBuilder << WrapName("FirstPage");
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionNavigateLastPage()
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("Named");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("N");
    objectBuilder << WrapName("LastPage");
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionNavigateNextPage()
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("Named");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("N");
    objectBuilder << WrapName("NextPage");
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionNavigatePrevPage()
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("Named");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("N");
    objectBuilder << WrapName("PrevPage");
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionResetForm()
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("ResetForm");
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionResetFormExcludedFields(PDFObjectReferenceVector fields)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("ResetForm");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Fields");
    objectBuilder << fields;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Flags");
    objectBuilder << 1;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionResetFormFields(PDFObjectReferenceVector fields)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("ResetForm");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Fields");
    objectBuilder << fields;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionSubmitForm(QString URL,
                                                              PDFFormSubmitFlags flags)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("SubmitForm");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("UF");
    objectBuilder << URL;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Flags");
    objectBuilder << flags;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionSubmitForm(QString URL,
                                                              PDFObjectReferenceVector fields,
                                                              PDFFormSubmitFlags flags)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("SubmitForm");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("UF");
    objectBuilder << URL;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Fields");
    objectBuilder << fields;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Flags");
    objectBuilder << flags;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionThread(PDFObjectReference thread,
                                                          PDFObjectReference bead)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("Thread");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("D");
    objectBuilder << thread;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("B");
    objectBuilder << bead;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionThread(PDFObjectReference fileSpecification,
                                                          PDFInteger thread,
                                                          PDFInteger bead)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("Thread");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder << fileSpecification;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("D");
    objectBuilder << thread;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("B");
    objectBuilder << bead;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionThread(PDFObjectReference fileSpecification,
                                                          PDFInteger thread)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("Thread");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder << fileSpecification;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("D");
    objectBuilder << thread;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionThread(PDFObjectReference thread)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("Thread");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("D");
    objectBuilder << thread;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createActionURI(QString URL)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Action");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << WrapName("URI");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("URI");
    objectBuilder << URL;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference actionReference = addObject(objectBuilder.takeObject());
    return actionReference;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationCaret(PDFObjectReference page,
                                                             QRectF rectangle,
                                                             PDFReal borderWidth,
                                                             QColor color,
                                                             QString title,
                                                             QString subject,
                                                             QString contents)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Caret");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << rectangle;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder << 4;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("M");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Border");
    objectBuilder << std::initializer_list<PDFReal>{ 0.0, 0.0, borderWidth };
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << WrapAnnotationColor(color);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << title;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Contents");
    objectBuilder << contents;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subj");
    objectBuilder << subject;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationCircle(PDFObjectReference page,
                                                              QRectF rectangle,
                                                              PDFReal borderWidth,
                                                              QColor fillColor,
                                                              QColor strokeColor,
                                                              QString title,
                                                              QString subject,
                                                              QString contents)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Circle");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << rectangle;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder << 4;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("M");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Border");
    objectBuilder << std::initializer_list<PDFReal>{ 0.0, 0.0, borderWidth };
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << WrapAnnotationColor(strokeColor);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("IC");
    objectBuilder << WrapAnnotationColor(fillColor);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << title;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Contents");
    objectBuilder << contents;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subj");
    objectBuilder << subject;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationFileAttachment(PDFObjectReference page,
                                                                      QPointF position,
                                                                      PDFObjectReference fileSpecification,
                                                                      FileAttachmentIcon icon,
                                                                      QString title,
                                                                      QString description)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("FileAttachment");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << QRectF(position, QSizeF(32, 32));
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("FS");
    objectBuilder << fileSpecification;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Name");
    objectBuilder << icon;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << title;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Contents");
    objectBuilder << description;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationReference = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationReference;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationReference);
    return annotationReference;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationFreeText(PDFObjectReference page,
                                                                QRectF boundingRectangle,
                                                                QRectF textRectangle,
                                                                QString title,
                                                                QString subject,
                                                                QString contents,
                                                                TextAlignment textAlignment,
                                                                QPointF startPoint,
                                                                QPointF kneePoint,
                                                                QPointF endPoint,
                                                                AnnotationLineEnding startLineType,
                                                                AnnotationLineEnding endLineType)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("FreeText");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << boundingRectangle;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder << 4;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("M");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << title;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Contents");
    objectBuilder << contents;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subj");
    objectBuilder << subject;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Q");
    objectBuilder << WrapFreeTextAlignment(textAlignment);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("DA");
    objectBuilder << WrapString(createFreeTextDefaultAppearance(createDefaultFreeTextStyle(textAlignment)));
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("RD");
    objectBuilder << getAnnotationReductionRectangle(boundingRectangle, textRectangle);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CL");
    objectBuilder.beginArray();
    objectBuilder << startPoint;
    objectBuilder << kneePoint;
    objectBuilder << endPoint;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("LE");
    objectBuilder.beginArray();
    objectBuilder << startLineType;
    objectBuilder << endLineType;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationFreeText(PDFObjectReference page,
                                                                QRectF rectangle,
                                                                QString title,
                                                                QString subject,
                                                                QString contents,
                                                                TextAlignment textAlignment)
{
    return createAnnotationFreeText(page, rectangle, title, subject, contents, createDefaultFreeTextStyle(textAlignment), false);
}


PDFObjectReference PDFDocumentBuilder::createAnnotationFreeText(PDFObjectReference page,
                                                                QRectF rectangle,
                                                                QString title,
                                                                QString subject,
                                                                QString contents,
                                                                const PDFFreeTextStyle& style,
                                                                bool autoResizeToContents,
                                                                PDFReal padding)
{
    // inkpage: a vertical text has a line break after each letter, centered
    PDFFreeTextStyle textStyle = style;
    if (style.vertical)
    {
        contents = createVerticalFreeText(contents);
        textStyle.textAlignment = Qt::AlignHCenter | (style.textAlignment & Qt::AlignVertical_Mask);
    }

    PDFObjectFactory objectBuilder;
    const QRectF finalRectangle = autoResizeToContents ? resizeFreeTextRectangleToContents(rectangle, contents, textStyle, padding) : rectangle;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("FreeText");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << finalRectangle;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder << 4;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("M");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << title;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Contents");
    objectBuilder << contents;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subj");
    objectBuilder << subject;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Q");
    objectBuilder << WrapFreeTextAlignment(textStyle.textAlignment);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("DA");
    objectBuilder << WrapString(createFreeTextDefaultAppearance(textStyle));
    objectBuilder.endDictionaryItem();
    if (style.vertical)
    {
        objectBuilder.beginDictionaryItem(FREE_TEXT_VERTICAL_KEY);
        objectBuilder << true;
        objectBuilder.endDictionaryItem();
    }
    if (style.backgroundColor.isValid())
    {
        // inkpage: background of the text box
        objectBuilder.beginDictionaryItem("IC");
        objectBuilder << WrapAnnotationColor(style.backgroundColor);
        objectBuilder.endDictionaryItem();
    }
    // inkpage: an inline text has no border (without the border entry, it gets the default
    // border of 1 point), the border is added in the annotation window
    objectBuilder.beginDictionaryItem("BS");
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("W");
    objectBuilder << 0.0;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationFreeText(PDFObjectReference page,
                                                                QRectF boundingRectangle,
                                                                QRectF textRectangle,
                                                                QString title,
                                                                QString subject,
                                                                QString contents,
                                                                TextAlignment textAlignment,
                                                                QPointF startPoint,
                                                                QPointF endPoint,
                                                                AnnotationLineEnding startLineType,
                                                                AnnotationLineEnding endLineType)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("FreeText");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << boundingRectangle;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder << 4;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("M");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << title;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Contents");
    objectBuilder << contents;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subj");
    objectBuilder << subject;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Q");
    objectBuilder << WrapFreeTextAlignment(textAlignment);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("DA");
    objectBuilder << WrapString(createFreeTextDefaultAppearance(createDefaultFreeTextStyle(textAlignment)));
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("RD");
    objectBuilder << getAnnotationReductionRectangle(boundingRectangle, textRectangle);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CL");
    objectBuilder.beginArray();
    objectBuilder << startPoint;
    objectBuilder << endPoint;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("LE");
    objectBuilder.beginArray();
    objectBuilder << startLineType;
    objectBuilder << endLineType;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationHighlight(PDFObjectReference page,
                                                                 QRectF rectangle,
                                                                 QColor color,
                                                                 QString title,
                                                                 QString subject,
                                                                 QString contents)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Highlight");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << rectangle;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("M");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << color;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("BM");
    objectBuilder << WrapName("Multiply");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << title;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Contents");
    objectBuilder << contents;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subj");
    objectBuilder << subject;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("QuadPoints");
    objectBuilder.beginArray();
    objectBuilder << rectangle.bottomLeft();
    objectBuilder << rectangle.bottomRight();
    objectBuilder << rectangle.topLeft();
    objectBuilder << rectangle.topRight();
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationHighlight(PDFObjectReference page,
                                                                 QRectF rectangle,
                                                                 QColor color)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Highlight");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << rectangle;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << color;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("BM");
    objectBuilder << WrapName("Multiply");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("QuadPoints");
    objectBuilder.beginArray();
    objectBuilder << rectangle.bottomLeft();
    objectBuilder << rectangle.bottomRight();
    objectBuilder << rectangle.topLeft();
    objectBuilder << rectangle.topRight();
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationHighlight(PDFObjectReference page,
                                                                 QPolygonF quadrilaterals,
                                                                 QColor color)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Highlight");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << color;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("BM");
    objectBuilder << WrapName("Multiply");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("QuadPoints");
    objectBuilder << quadrilaterals;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationInk(PDFObjectReference page,
                                                           QPolygonF inkPoints,
                                                           PDFReal borderWidth,
                                                           QColor strokeColor,
                                                           QString title,
                                                           QString subject,
                                                           QString contents)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Ink");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << inkPoints.boundingRect();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder << 4;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("InkList");
    objectBuilder.beginArray();
    objectBuilder << inkPoints;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("M");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Border");
    objectBuilder << std::initializer_list<PDFReal>{ 0.0, 0.0, borderWidth };
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << WrapAnnotationColor(strokeColor);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << title;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Contents");
    objectBuilder << contents;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subj");
    objectBuilder << subject;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationInk(PDFObjectReference page,
                                                           Polygons inkPoints,
                                                           PDFReal borderWidth,
                                                           QColor strokeColor,
                                                           QString title,
                                                           QString subject,
                                                           QString contents)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Ink");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << getPolygonsBoundingRect(inkPoints);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder << 4;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("InkList");
    objectBuilder << inkPoints;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("M");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Border");
    objectBuilder << std::initializer_list<PDFReal>{ 0.0, 0.0, borderWidth };
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << WrapAnnotationColor(strokeColor);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << title;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Contents");
    objectBuilder << contents;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subj");
    objectBuilder << subject;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationLine(PDFObjectReference page,
                                                            QRectF boundingRect,
                                                            QPointF startPoint,
                                                            QPointF endPoint,
                                                            PDFReal lineWidth,
                                                            QColor fillColor,
                                                            QColor strokeColor,
                                                            QString title,
                                                            QString subject,
                                                            QString contents,
                                                            AnnotationLineEnding startLineType,
                                                            AnnotationLineEnding endLineType)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Line");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << boundingRect;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder << 4;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("L");
    objectBuilder.beginArray();
    objectBuilder << startPoint.x();
    objectBuilder << startPoint.y();
    objectBuilder << endPoint.x();
    objectBuilder << endPoint.y();
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("LE");
    objectBuilder.beginArray();
    objectBuilder << startLineType;
    objectBuilder << endLineType;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("M");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Border");
    objectBuilder << std::initializer_list<PDFReal>{ 0.0, 0.0, lineWidth };
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << WrapAnnotationColor(strokeColor);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("IC");
    objectBuilder << WrapAnnotationColor(fillColor);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << title;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Contents");
    objectBuilder << contents;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subj");
    objectBuilder << subject;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationLine(PDFObjectReference page,
                                                            QRectF boundingRect,
                                                            QPointF startPoint,
                                                            QPointF endPoint,
                                                            PDFReal lineWidth,
                                                            QColor fillColor,
                                                            QColor strokeColor,
                                                            QString title,
                                                            QString subject,
                                                            QString contents,
                                                            AnnotationLineEnding startLineType,
                                                            AnnotationLineEnding endLineType,
                                                            PDFReal leaderLineLength,
                                                            PDFReal leaderLineOffset,
                                                            PDFReal leaderLineExtension,
                                                            bool displayContents,
                                                            bool displayedContentsTopAlign)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Line");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << boundingRect;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder << 4;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("L");
    objectBuilder.beginArray();
    objectBuilder << startPoint.x();
    objectBuilder << startPoint.y();
    objectBuilder << endPoint.x();
    objectBuilder << endPoint.y();
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("LE");
    objectBuilder.beginArray();
    objectBuilder << startLineType;
    objectBuilder << endLineType;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("M");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Border");
    objectBuilder << std::initializer_list<PDFReal>{ 0.0, 0.0, lineWidth };
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << WrapAnnotationColor(strokeColor);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("IC");
    objectBuilder << WrapAnnotationColor(fillColor);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << title;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Contents");
    objectBuilder << contents;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subj");
    objectBuilder << subject;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("LL");
    objectBuilder << leaderLineLength;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("LLO");
    objectBuilder << leaderLineOffset;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("LLE");
    objectBuilder << leaderLineExtension;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Cap");
    objectBuilder << displayContents;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CP");
    objectBuilder << (displayedContentsTopAlign ? WrapName("Top") : WrapName("Inline"));
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationLink(PDFObjectReference page,
                                                            QRectF linkRectangle,
                                                            QString URL,
                                                            LinkHighlightMode highlightMode)
{
    PDFObjectFactory objectBuilder;

    return createAnnotationLink(page, linkRectangle, createActionURI(URL), highlightMode);
}


PDFObjectReference PDFDocumentBuilder::createAnnotationLink(PDFObjectReference page,
                                                            QRectF linkRectangle,
                                                            PDFObjectReference action,
                                                            LinkHighlightMode highlightMode)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Link");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << linkRectangle;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("A");
    objectBuilder << action;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("H");
    objectBuilder << highlightMode;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationReference = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationReference;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationReference);
    return annotationReference;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationPolygon(PDFObjectReference page,
                                                               QPolygonF polygon,
                                                               PDFReal borderWidth,
                                                               QColor fillColor,
                                                               QColor strokeColor,
                                                               QString title,
                                                               QString subject,
                                                               QString contents)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Polygon");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << polygon.boundingRect();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder << 4;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Vertices");
    objectBuilder << polygon;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("M");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Border");
    objectBuilder << std::initializer_list<PDFReal>{ 0.0, 0.0, borderWidth };
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << WrapAnnotationColor(strokeColor);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("IC");
    objectBuilder << WrapAnnotationColor(fillColor);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << title;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Contents");
    objectBuilder << contents;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subj");
    objectBuilder << subject;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationPolyline(PDFObjectReference page,
                                                                QPolygonF polyline,
                                                                PDFReal borderWidth,
                                                                QColor fillColor,
                                                                QColor strokeColor,
                                                                QString title,
                                                                QString subject,
                                                                QString contents,
                                                                AnnotationLineEnding startLineType,
                                                                AnnotationLineEnding endLineType)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("PolyLine");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << polyline.boundingRect();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder << 4;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Vertices");
    objectBuilder << polyline;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("M");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Border");
    objectBuilder << std::initializer_list<PDFReal>{ 0.0, 0.0, borderWidth };
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << WrapAnnotationColor(strokeColor);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("IC");
    objectBuilder << WrapAnnotationColor(fillColor);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << title;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Contents");
    objectBuilder << contents;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subj");
    objectBuilder << subject;
    objectBuilder.endDictionaryItem();
    // inkpage: the line endings are the entry LE (upstream wrote them under an empty key)
    objectBuilder.beginDictionaryItem("LE");
    objectBuilder.beginArray();
    objectBuilder << startLineType;
    objectBuilder << endLineType;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationPopup(PDFObjectReference page,
                                                             PDFObjectReference parentAnnotation,
                                                             QRectF rectangle,
                                                             bool opened)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Popup");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << rectangle;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Parent");
    objectBuilder << parentAnnotation;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Open");
    objectBuilder << opened;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference popupAnnotation = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Popup");
    objectBuilder << popupAnnotation;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject upgradedParentAnnotation = objectBuilder.takeObject();
    mergeTo(parentAnnotation, upgradedParentAnnotation);
    updateAnnotationAppearanceStreams(popupAnnotation);
    return popupAnnotation;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationRedact(PDFObjectReference page,
                                                              QRectF rectangle,
                                                              QColor fillColor,
                                                              QColor strokeColor)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Redact");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << rectangle;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << strokeColor;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("IC");
    objectBuilder << fillColor;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("QuadPoints");
    objectBuilder.beginArray();
    objectBuilder << rectangle.bottomLeft();
    objectBuilder << rectangle.bottomRight();
    objectBuilder << rectangle.topLeft();
    objectBuilder << rectangle.topRight();
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationRedact(PDFObjectReference page,
                                                              QPolygonF quadrilaterals,
                                                              QColor fillColor,
                                                              QColor strokeColor)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Redact");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << strokeColor;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("IC");
    objectBuilder << fillColor;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("QuadPoints");
    objectBuilder << quadrilaterals;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationSquare(PDFObjectReference page,
                                                              QRectF rectangle,
                                                              PDFReal borderWidth,
                                                              QColor fillColor,
                                                              QColor strokeColor,
                                                              QString title,
                                                              QString subject,
                                                              QString contents)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Square");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << rectangle;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder << 4;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("M");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Border");
    objectBuilder << std::initializer_list<PDFReal>{ 0.0, 0.0, borderWidth };
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << WrapAnnotationColor(strokeColor);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("IC");
    objectBuilder << WrapAnnotationColor(fillColor);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << title;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Contents");
    objectBuilder << contents;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subj");
    objectBuilder << subject;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationSquiggly(PDFObjectReference page,
                                                                QRectF rectangle,
                                                                QColor color)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Squiggly");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << rectangle;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << color;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("QuadPoints");
    objectBuilder.beginArray();
    objectBuilder << rectangle.bottomLeft();
    objectBuilder << rectangle.bottomRight();
    objectBuilder << rectangle.topLeft();
    objectBuilder << rectangle.topRight();
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationSquiggly(PDFObjectReference page,
                                                                QPolygonF quadrilaterals,
                                                                QColor color)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Squiggly");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << color;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("QuadPoints");
    objectBuilder << quadrilaterals;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationSquiggly(PDFObjectReference page,
                                                                QRectF rectangle,
                                                                QColor color,
                                                                QString title,
                                                                QString subject,
                                                                QString contents)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Squiggly");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << rectangle;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("M");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << color;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << title;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Contents");
    objectBuilder << contents;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subj");
    objectBuilder << subject;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("QuadPoints");
    objectBuilder.beginArray();
    objectBuilder << rectangle.bottomLeft();
    objectBuilder << rectangle.bottomRight();
    objectBuilder << rectangle.topLeft();
    objectBuilder << rectangle.topRight();
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationStamp(PDFObjectReference page,
                                                             QRectF rectangle,
                                                             Stamp stampType,
                                                             QString title,
                                                             QString subject,
                                                             QString contents)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Stamp");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << rectangle;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Name");
    objectBuilder << stampType;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("M");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << title;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Contents");
    objectBuilder << contents;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subj");
    objectBuilder << subject;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationStrikeout(PDFObjectReference page,
                                                                 QRectF rectangle,
                                                                 QColor color,
                                                                 QString title,
                                                                 QString subject,
                                                                 QString contents)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("StrikeOut");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << rectangle;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("M");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << color;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << title;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Contents");
    objectBuilder << contents;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subj");
    objectBuilder << subject;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("QuadPoints");
    objectBuilder.beginArray();
    objectBuilder << rectangle.bottomLeft();
    objectBuilder << rectangle.bottomRight();
    objectBuilder << rectangle.topLeft();
    objectBuilder << rectangle.topRight();
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationStrikeout(PDFObjectReference page,
                                                                 QRectF rectangle,
                                                                 QColor color)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("StrikeOut");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << rectangle;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << color;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("QuadPoints");
    objectBuilder.beginArray();
    objectBuilder << rectangle.bottomLeft();
    objectBuilder << rectangle.bottomRight();
    objectBuilder << rectangle.topLeft();
    objectBuilder << rectangle.topRight();
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationStrikeout(PDFObjectReference page,
                                                                 QPolygonF quadrilaterals,
                                                                 QColor color)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("StrikeOut");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << color;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("QuadPoints");
    objectBuilder << quadrilaterals;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationText(PDFObjectReference page,
                                                            QRectF rectangle,
                                                            TextAnnotationIcon iconType,
                                                            QString title,
                                                            QString subject,
                                                            QString contents,
                                                            bool open)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Text");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << rectangle;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Name");
    objectBuilder << iconType;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("F");
    objectBuilder << 4;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("M");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << title;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Contents");
    objectBuilder << contents;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subj");
    objectBuilder << subject;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Open");
    objectBuilder << open;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    PDFObjectReference popupAnnotation = createAnnotationPopup(page, annotationObject, getPopupWindowRect(rectangle), false);

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Popup");
    objectBuilder << popupAnnotation;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updateAnnotationPopup = objectBuilder.takeObject();
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder << popupAnnotation;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    mergeTo(annotationObject, updateAnnotationPopup);
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationUnderline(PDFObjectReference page,
                                                                 QRectF rectangle,
                                                                 QColor color)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Underline");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << rectangle;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << color;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("QuadPoints");
    objectBuilder.beginArray();
    objectBuilder << rectangle.bottomLeft();
    objectBuilder << rectangle.bottomRight();
    objectBuilder << rectangle.topLeft();
    objectBuilder << rectangle.topRight();
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationUnderline(PDFObjectReference page,
                                                                 QPolygonF quadrilaterals,
                                                                 QColor color)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Underline");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << color;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("QuadPoints");
    objectBuilder << quadrilaterals;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createAnnotationUnderline(PDFObjectReference page,
                                                                 QRectF rectangle,
                                                                 QColor color,
                                                                 QString title,
                                                                 QString subject,
                                                                 QString contents)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Underline");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << rectangle;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("M");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << color;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << title;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Contents");
    objectBuilder << contents;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subj");
    objectBuilder << subject;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("QuadPoints");
    objectBuilder.beginArray();
    objectBuilder << rectangle.bottomLeft();
    objectBuilder << rectangle.bottomRight();
    objectBuilder << rectangle.topLeft();
    objectBuilder << rectangle.topRight();
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference annotationObject = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder.beginArray();
    objectBuilder << annotationObject;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageAnnots = objectBuilder.takeObject();
    appendTo(page, pageAnnots);
    updateAnnotationAppearanceStreams(annotationObject);
    return annotationObject;
}


PDFObjectReference PDFDocumentBuilder::createCatalog()
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Catalog");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Pages");
    objectBuilder << createCatalogPageTreeRoot();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference catalogReference = addObject(objectBuilder.takeObject());
    return catalogReference;
}


PDFObjectReference PDFDocumentBuilder::createCatalogPageTreeRoot()
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Pages");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Kids");
    objectBuilder << WrapEmptyArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Count");
    objectBuilder << 0;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference pageTreeRoot = addObject(objectBuilder.takeObject());
    return pageTreeRoot;
}


PDFObjectReference PDFDocumentBuilder::createDocumentPartItem(PDFObjectReference startPage,
                                                              PDFObjectReference endPage,
                                                              PDFObjectReference parent)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("DPart");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Parent");
    objectBuilder << parent;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Start");
    objectBuilder << startPage;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("End");
    objectBuilder << endPage;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference documentPart = addObject(objectBuilder.takeObject());
    return documentPart;
}


PDFObjectReference PDFDocumentBuilder::createDocumentPartRoot()
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("DPart");
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference rootNodeReference = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("DPartRoot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("DPartRootNode");
    objectBuilder << rootNodeReference;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference documentPartReference = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Parent");
    objectBuilder << documentPartReference;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedRootNode = objectBuilder.takeObject();
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("DPartRoot");
    objectBuilder << documentPartReference;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedCatalog = objectBuilder.takeObject();
    mergeTo(rootNodeReference, updatedRootNode);
    mergeTo(getCatalogReference(), updatedCatalog);
    return rootNodeReference;
}


PDFObjectReference PDFDocumentBuilder::createFileSpecification(QString fileName,
                                                               QString description)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("UF");
    objectBuilder << fileName;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Desc");
    objectBuilder << description;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference fileSpecification = addObject(objectBuilder.takeObject());
    return fileSpecification;
}


PDFObjectReference PDFDocumentBuilder::createFileSpecification(QString fileName)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("UF");
    objectBuilder << fileName;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference fileSpecification = addObject(objectBuilder.takeObject());
    return fileSpecification;
}


PDFObjectReference PDFDocumentBuilder::createFormFieldSignature(QString fieldName,
                                                                PDFObjectReferenceVector kids,
                                                                PDFObjectReference signatureValue)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("FT");
    objectBuilder << WrapName("Sig");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Kids");
    objectBuilder << kids;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << fieldName;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("V");
    objectBuilder << signatureValue;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference formFieldSignature = addObject(objectBuilder.takeObject());
    return formFieldSignature;
}


void PDFDocumentBuilder::createFormFieldWidget(PDFObjectReference formField,
                                               PDFObjectReference page,
                                               PDFObjectReference appearanceStream,
                                               QRectF rect)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Widget");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << rect;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("AP");
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("N");
    objectBuilder << appearanceStream;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject widgetObject = objectBuilder.takeObject();
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder << std::array{ formField };
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageObject = objectBuilder.takeObject();
    mergeTo(formField, widgetObject);
    appendTo(page, pageObject);
}


void PDFDocumentBuilder::createInvisibleFormFieldWidget(PDFObjectReference formField,
                                                        PDFObjectReference page)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("P");
    objectBuilder << page;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << std::array{ 0.0, 0.0, 0.0, 0.0 };
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Subtype");
    objectBuilder << WrapName("Widget");
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName("Annot");
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject widgetObject = objectBuilder.takeObject();
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Annots");
    objectBuilder << std::array{ formField };
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject pageObject = objectBuilder.takeObject();
    mergeTo(formField, widgetObject);
    appendTo(page, pageObject);
}


PDFObjectReference PDFDocumentBuilder::createSignatureDictionary(QByteArray filter,
                                                                 QByteArray subfilter,
                                                                 QByteArray contents,
                                                                 QDateTime signingTime,
                                                                 PDFInteger byteRangeItem,
                                                                 QByteArray type)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Type");
    objectBuilder << WrapName(type);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Filter");
    objectBuilder << WrapName(filter);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("SubFilter");
    objectBuilder << WrapName(subfilter);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("ByteRange");
    objectBuilder << std::array{ byteRangeItem, byteRangeItem, byteRangeItem, byteRangeItem };
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Contents");
    objectBuilder << WrapString(contents);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("M");
    objectBuilder << signingTime;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference signatureDictionary = addObject(objectBuilder.takeObject());
    return signatureDictionary;
}


PDFObject PDFDocumentBuilder::createTrailerDictionary(PDFObjectReference catalog)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Producer");
    objectBuilder << getProducerString();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("ModDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObjectReference infoDictionary = addObject(objectBuilder.takeObject());
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Size");
    objectBuilder << 1;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Root");
    objectBuilder << catalog;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Info");
    objectBuilder << infoDictionary;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject trailerDictionary = objectBuilder.takeObject();
    return trailerDictionary;
}


void PDFDocumentBuilder::removeDocumentActions()
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("OpenAction");
    objectBuilder << PDFObject();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("AA");
    objectBuilder << PDFObject();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedCatalog = objectBuilder.takeObject();
    mergeTo(getCatalogReference(), updatedCatalog);
}


void PDFDocumentBuilder::removeEncryption()
{
    PDFObjectFactory objectBuilder;

    setSecurityHandler(nullptr);
}


void PDFDocumentBuilder::removeOutline()
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Outlines");
    objectBuilder << PDFObject();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedCatalog = objectBuilder.takeObject();
    mergeTo(getCatalogReference(), updatedCatalog);
}


void PDFDocumentBuilder::removeStructureTree()
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("StructTreeRoot");
    objectBuilder << PDFObject();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("MarkInfo");
    objectBuilder << PDFObject();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedCatalog = objectBuilder.takeObject();
    mergeTo(getCatalogReference(), updatedCatalog);
}


void PDFDocumentBuilder::removeThreads()
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Threads");
    objectBuilder << PDFObject();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedCatalog = objectBuilder.takeObject();
    mergeTo(getCatalogReference(), updatedCatalog);
}


void PDFDocumentBuilder::setAnnotationAppearanceState(PDFObjectReference annotation,
                                                      QByteArray appearanceState)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("AS");
    objectBuilder << WrapName(appearanceState);
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject annotationObject = objectBuilder.takeObject();
    mergeTo(annotation, annotationObject);
}


void PDFDocumentBuilder::setAnnotationBorder(PDFObjectReference annotation,
                                             PDFReal hRadius,
                                             PDFReal vRadius,
                                             PDFReal width)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Border");
    objectBuilder.beginArray();
    objectBuilder << hRadius;
    objectBuilder << vRadius;
    objectBuilder << width;
    objectBuilder.endArray();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject annotationObject = objectBuilder.takeObject();
    mergeTo(annotation, annotationObject);
}


void PDFDocumentBuilder::setAnnotationBorderStyle(PDFObjectReference annotation,
                                                  AnnotationBorderStyle style,
                                                  PDFReal width)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("BS");
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("W");
    objectBuilder << width;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("S");
    objectBuilder << style;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject annotationObject = objectBuilder.takeObject();
    mergeTo(annotation, annotationObject);
}


void PDFDocumentBuilder::setAnnotationColor(PDFObjectReference annotation,
                                            QColor color)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("C");
    objectBuilder << WrapAnnotationColor(color);
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject annotationObject = objectBuilder.takeObject();
    mergeTo(annotation, annotationObject);
}


void PDFDocumentBuilder::setAnnotationContents(PDFObjectReference annotation,
                                               QString contents)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Contents");
    objectBuilder << contents;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject annotationObject = objectBuilder.takeObject();
    mergeTo(annotation, annotationObject);
}


void PDFDocumentBuilder::setAnnotationFillOpacity(PDFObjectReference annotation,
                                                  PDFReal opacity)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("ca");
    objectBuilder << opacity;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject annotationObject = objectBuilder.takeObject();
    mergeTo(annotation, annotationObject);
}


void PDFDocumentBuilder::setAnnotationOpacity(PDFObjectReference annotation,
                                              PDFReal opacity)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("CA");
    objectBuilder << opacity;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject annotationObject = objectBuilder.takeObject();
    mergeTo(annotation, annotationObject);
}


void PDFDocumentBuilder::setAnnotationOpenState(PDFObjectReference annotation,
                                                bool isOpen)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Open");
    objectBuilder << isOpen;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject annotationObject = objectBuilder.takeObject();
    mergeTo(annotation, annotationObject);
}


void PDFDocumentBuilder::setAnnotationQuadPoints(PDFObjectReference annotation,
                                                 QPolygonF quadrilaterals)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("QuadPoints");
    objectBuilder << quadrilaterals;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject annotationObject = objectBuilder.takeObject();
    mergeTo(annotation, annotationObject);
}


void PDFDocumentBuilder::setAnnotationRedactText(PDFObjectReference annotation,
                                                 QString overlayText,
                                                 bool repeat)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("OverlayText");
    objectBuilder << overlayText;
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("Repeat");
    objectBuilder << repeat;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject annotationObject = objectBuilder.takeObject();
    mergeTo(annotation, annotationObject);
}


void PDFDocumentBuilder::setAnnotationRichText(PDFObjectReference annotation,
                                               QString richText)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("RC");
    objectBuilder << richText;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject annotationObject = objectBuilder.takeObject();
    mergeTo(annotation, annotationObject);
}


void PDFDocumentBuilder::setAnnotationSubject(PDFObjectReference annotation,
                                              QString subject)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Subj");
    objectBuilder << subject;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject annotationObject = objectBuilder.takeObject();
    mergeTo(annotation, annotationObject);
}


void PDFDocumentBuilder::setAnnotationTitle(PDFObjectReference annotation,
                                            QString title)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("T");
    objectBuilder << title;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject annotationObject = objectBuilder.takeObject();
    mergeTo(annotation, annotationObject);
}


void PDFDocumentBuilder::setFreeTextAnnotationStyle(PDFObjectReference annotation,
                                                    const PDFFreeTextStyle& style)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Q");
    objectBuilder << WrapFreeTextAlignment(style.textAlignment);
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("DA");
    objectBuilder << WrapString(createFreeTextDefaultAppearance(style));
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();

    PDFObject annotationObject = objectBuilder.takeObject();
    mergeTo(annotation, annotationObject);
    updateAnnotationAppearanceStreams(annotation);
}


void PDFDocumentBuilder::resizeFreeTextAnnotationToContents(PDFObjectReference annotation,
                                                            const PDFFreeTextStyle& style,
                                                            PDFReal padding)
{
    const PDFObject& annotationObject = getObjectByReference(annotation);
    const PDFDictionary* annotationDictionary = getDictionaryFromObject(annotationObject);
    if (!annotationDictionary)
    {
        return;
    }

    PDFDocumentDataLoaderDecorator loader(&m_storage);
    const QRectF currentRect = loader.readRectangle(annotationDictionary->get("Rect"), QRectF());
    if (!currentRect.isValid())
    {
        return;
    }

    const QString contents = loader.readTextString(annotationDictionary->get("Contents"), QString());
    const QRectF resizedRect = resizeFreeTextRectangleToContents(currentRect, contents, style, padding);

    PDFObjectFactory objectBuilder;
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Rect");
    objectBuilder << resizedRect;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();

    mergeTo(annotation, objectBuilder.takeObject());
    updateAnnotationAppearanceStreams(annotation);
}


void PDFDocumentBuilder::setCatalogAcroForm(PDFObjectReference acroForm)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("AcroForm");
    objectBuilder << acroForm;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedCatalog = objectBuilder.takeObject();
    mergeTo(getCatalogReference(), updatedCatalog);
}


void PDFDocumentBuilder::setCatalogNames(PDFObjectReference names)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Names");
    objectBuilder << ((names.isValid()) ? PDFObject::createReference(names) : PDFObject());
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedCatalog = objectBuilder.takeObject();
    mergeTo(getCatalogReference(), updatedCatalog);
}


void PDFDocumentBuilder::setCatalogOptionalContentProperties(PDFObjectReference ocProperties)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("OCProperties");
    objectBuilder << ocProperties;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedCatalog = objectBuilder.takeObject();
    mergeTo(getCatalogReference(), updatedCatalog);
}


void PDFDocumentBuilder::setDocumentAuthor(QString author)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Author");
    objectBuilder << author;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject info = objectBuilder.takeObject();
    updateDocumentInfo(qMove(info));
}


void PDFDocumentBuilder::setDocumentCreationDate(QDateTime creationDate)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("CreationDate");
    objectBuilder << creationDate;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject info = objectBuilder.takeObject();
    updateDocumentInfo(qMove(info));
}


void PDFDocumentBuilder::setDocumentCreator(QString creator)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Creator");
    objectBuilder << creator;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject info = objectBuilder.takeObject();
    updateDocumentInfo(qMove(info));
}


void PDFDocumentBuilder::setDocumentKeywords(QString keywords)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Keywords");
    objectBuilder << keywords;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject info = objectBuilder.takeObject();
    updateDocumentInfo(qMove(info));
}


void PDFDocumentBuilder::setDocumentProducer(QString producer)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Producer");
    objectBuilder << producer;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject info = objectBuilder.takeObject();
    updateDocumentInfo(qMove(info));
}


void PDFDocumentBuilder::setDocumentSubject(QString subject)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Subject");
    objectBuilder << subject;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject info = objectBuilder.takeObject();
    updateDocumentInfo(qMove(info));
}


void PDFDocumentBuilder::setDocumentTitle(QString title)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Title");
    objectBuilder << title;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject info = objectBuilder.takeObject();
    updateDocumentInfo(qMove(info));
}


void PDFDocumentBuilder::setFormFieldChoiceIndices(PDFObjectReference formField,
                                                   PDFIntegerVector indices)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("I");
    objectBuilder << indices;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject formFieldObject = objectBuilder.takeObject();
    mergeTo(formField, formFieldObject);
}


void PDFDocumentBuilder::setFormFieldChoiceTopIndex(PDFObjectReference formField,
                                                    PDFInteger topIndex)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("TI");
    objectBuilder << topIndex;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject formFieldObject = objectBuilder.takeObject();
    mergeTo(formField, formFieldObject);
}


void PDFDocumentBuilder::setFormFieldValue(PDFObjectReference formField,
                                           PDFObject value)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("V");
    objectBuilder << value;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject formFieldObject = objectBuilder.takeObject();
    mergeTo(formField, formFieldObject);
}


void PDFDocumentBuilder::setLanguage(QLocale locale)
{
    PDFObjectFactory objectBuilder;

    setLanguage(locale.name());
}


void PDFDocumentBuilder::setLanguage(QString language)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Lang");
    objectBuilder << language;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedCatalog = objectBuilder.takeObject();
    mergeTo(getCatalogReference(), updatedCatalog);
}


void PDFDocumentBuilder::setOutline(PDFObjectReference outline)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Outlines");
    objectBuilder << outline;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedCatalog = objectBuilder.takeObject();
    mergeTo(getCatalogReference(), updatedCatalog);
}


void PDFDocumentBuilder::setPageArtBox(PDFObjectReference page,
                                       QRectF box)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("ArtBox");
    objectBuilder << box;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedPageObject = objectBuilder.takeObject();
    mergeTo(page, updatedPageObject);
}


void PDFDocumentBuilder::setPageBleedBox(PDFObjectReference page,
                                         QRectF box)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("BleedBox");
    objectBuilder << box;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedPageObject = objectBuilder.takeObject();
    mergeTo(page, updatedPageObject);
}


void PDFDocumentBuilder::setPageCropBox(PDFObjectReference page,
                                        QRectF box)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("CropBox");
    objectBuilder << box;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedPageObject = objectBuilder.takeObject();
    mergeTo(page, updatedPageObject);
}


void PDFDocumentBuilder::setPageDocumentPart(PDFObjectReference page,
                                             PDFObjectReference documentPart)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("DPart");
    objectBuilder << documentPart;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedPage = objectBuilder.takeObject();
    mergeTo(page, updatedPage);
}


void PDFDocumentBuilder::setPageMediaBox(PDFObjectReference page,
                                         QRectF box)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("MediaBox");
    objectBuilder << box;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedPageObject = objectBuilder.takeObject();
    mergeTo(page, updatedPageObject);
}


void PDFDocumentBuilder::setPageRotation(PDFObjectReference page,
                                         PageRotation rotation)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Rotate");
    objectBuilder << rotation;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedPageObject = objectBuilder.takeObject();
    mergeTo(page, updatedPageObject);
}


void PDFDocumentBuilder::setPageTrimBox(PDFObjectReference page,
                                        QRectF box)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("TrimBox");
    objectBuilder << box;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedPageObject = objectBuilder.takeObject();
    mergeTo(page, updatedPageObject);
}


void PDFDocumentBuilder::setPageUserUnit(PDFObjectReference page,
                                         PDFReal unit)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("UserUnit");
    objectBuilder << unit;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedPageObject = objectBuilder.takeObject();
    mergeTo(page, updatedPageObject);
}


void PDFDocumentBuilder::setSignatureContactInfo(PDFObjectReference signatureDictionary,
                                                 QString contactInfoText)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("ContactInfo");
    objectBuilder << contactInfoText;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedSignatureDictionary = objectBuilder.takeObject();
    mergeTo(signatureDictionary, updatedSignatureDictionary);
}


void PDFDocumentBuilder::setSignatureReason(PDFObjectReference signatureDictionary,
                                            QString reasonText)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Reason");
    objectBuilder << reasonText;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedSignatureDictionary = objectBuilder.takeObject();
    mergeTo(signatureDictionary, updatedSignatureDictionary);
}


void PDFDocumentBuilder::updateTrailerDictionary(PDFInteger objectCount)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Size");
    objectBuilder << objectCount;
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject trailerDictionary = objectBuilder.takeObject();
    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Producer");
    objectBuilder << getProducerString();
    objectBuilder.endDictionaryItem();
    objectBuilder.beginDictionaryItem("ModDate");
    objectBuilder << WrapCurrentDateTime();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedInfoDictionary = objectBuilder.takeObject();
    m_storage.updateTrailerDictionary(qMove(trailerDictionary));
    updateDocumentInfo(qMove(updatedInfoDictionary));
}


void PDFDocumentBuilder::removePageThumbnail(PDFObjectReference pageReference)
{
    PDFObjectFactory objectBuilder;

    objectBuilder.beginDictionary();
    objectBuilder.beginDictionaryItem("Thumb");
    objectBuilder << PDFObject();
    objectBuilder.endDictionaryItem();
    objectBuilder.endDictionary();
    PDFObject updatedPageObject = objectBuilder.takeObject();
    mergeTo(pageReference, updatedPageObject);
}


PDFObjectReference PDFDocumentBuilder::createSignatureDictionary(QByteArray filter,
                                                                 QByteArray subfilter,
                                                                 QByteArray contents,
                                                                 QDateTime signingTime,
                                                                 PDFInteger byteRangeItem)
{
    return createSignatureDictionary(filter, subfilter, contents, signingTime, byteRangeItem, "Sig");
}

}   // namespace pdf
