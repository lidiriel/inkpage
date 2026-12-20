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

#include "predictivekeymap.h"

namespace pdfplugin
{

PredictiveKeyMap::KeyAction PredictiveKeyMap::actionForKey(int key, Qt::KeyboardModifiers modifiers, const QString& text, int wordCount, int visibleCount, bool listShown, AcceptKeys acceptKeys)
{
    modifiers &= ~Qt::KeypadModifier;

    const bool isEnter = key == Qt::Key_Return || key == Qt::Key_Enter;
    const bool isTab = key == Qt::Key_Tab;
    const bool isAcceptKey = (isEnter && acceptKeys != AcceptKeys::Tab) || (isTab && acceptKeys != AcceptKeys::Enter);

    if (modifiers == Qt::NoModifier && isAcceptKey)
    {
        return { Action::Accept, true };
    }

    if (modifiers == Qt::NoModifier && key == Qt::Key_Escape)
    {
        return { Action::Close, true };
    }

    if (modifiers == Qt::NoModifier && (key == Qt::Key_Down || key == Qt::Key_Up) && listShown && wordCount > 1)
    {
        return { Action::Move, true, -1, key == Qt::Key_Down ? 1 : -1 };
    }

    if (modifiers == Qt::NoModifier && (key == Qt::Key_PageDown || key == Qt::Key_PageUp) && listShown && wordCount > 1)
    {
        return { Action::Page, true, -1, key == Qt::Key_PageDown ? 1 : -1 };
    }

    if (modifiers == Qt::AltModifier && key >= Qt::Key_1 && key <= Qt::Key_9 && listShown)
    {
        const int index = key - Qt::Key_1;
        if (index < visibleCount)
        {
            return { Action::Pick, true, index };
        }
    }

    switch (key)
    {
        case Qt::Key_Shift:
        case Qt::Key_Control:
        case Qt::Key_Alt:
        case Qt::Key_AltGr:
        case Qt::Key_Meta:
        case Qt::Key_Super_L:
        case Qt::Key_Super_R:
        case Qt::Key_Hyper_L:
        case Qt::Key_Hyper_R:
        case Qt::Key_CapsLock:
        case Qt::Key_NumLock:
            // A modifier alone
            return { Action::Keep, false };

        default:
            break;
    }

    if (key >= Qt::Key_Dead_Grave && key <= Qt::Key_Dead_Longsolidusoverlay)
    {
        // A dead key: the letter is composed with the next key
        return { Action::Keep, false };
    }

    if ((key == 0 || key == Qt::Key_unknown) && text.isEmpty())
    {
        return { Action::Keep, false };
    }

    return { Action::Close, false };
}

PredictiveKeyMap::AcceptKeys PredictiveKeyMap::getAcceptKeys(const QString& value)
{
    if (value == QLatin1String("tab"))
    {
        return AcceptKeys::Tab;
    }
    if (value == QLatin1String("tab_enter"))
    {
        return AcceptKeys::TabOrEnter;
    }
    return AcceptKeys::Enter;
}

QString PredictiveKeyMap::getAcceptKeysValue(AcceptKeys acceptKeys)
{
    switch (acceptKeys)
    {
        case AcceptKeys::Tab:
            return QStringLiteral("tab");
        case AcceptKeys::TabOrEnter:
            return QStringLiteral("tab_enter");
        case AcceptKeys::Enter:
            break;
    }
    return QStringLiteral("enter");
}

}   // namespace pdfplugin
