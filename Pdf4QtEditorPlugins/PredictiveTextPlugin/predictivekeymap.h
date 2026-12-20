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

#ifndef PREDICTIVEKEYMAP_H
#define PREDICTIVEKEYMAP_H

#include <QString>
#include <Qt>

namespace pdfplugin
{

/// What a key does while suggestions are shown (port of keymap.py of
/// Predictive Writer). The suggestions are shown only in a list: no letter of
/// a suggestion is in the text before it is accepted.
class PredictiveKeyMap
{
public:
    enum class Action
    {
        Accept, ///< The highlighted word is put in the text
        Pick,   ///< The word at \ref KeyAction::index is put in the text
        Move,   ///< The highlight moves by \ref KeyAction::delta rows (wraps around)
        Page,   ///< The highlight moves by \ref KeyAction::delta pages (stops at the ends)
        Close,  ///< The list is closed
        Keep    ///< The key is ignored, the list stays as it is
    };

    /// Keys accepting the highlighted word
    enum class AcceptKeys
    {
        Enter,
        Tab,
        TabOrEnter
    };

    struct KeyAction
    {
        Action action = Action::Keep;
        bool consume = false; ///< True: the editor does not get the key
        int index = -1;       ///< For Pick: row among the visible rows
        int delta = 0;        ///< For Move and Page

        bool operator==(const KeyAction&) const = default;
    };

    /// Decides what a key does while suggestions are shown.
    /// \param key Qt key code (Alt+1...Alt+9 are given as Qt::Key_1...Qt::Key_9)
    /// \param modifiers Keyboard modifiers (the keypad modifier is ignored)
    /// \param text Text of the key (empty for a modifier key)
    /// \param wordCount Number of suggestions, including those reached by scrolling
    /// \param visibleCount Rows visible in the list (Alt+1...Alt+9 pick among them)
    /// \param listShown True, if the list is visible
    /// \param acceptKeys Keys accepting the highlighted word; the other one closes
    ///        the list and reaches the editor
    static KeyAction actionForKey(int key, Qt::KeyboardModifiers modifiers, const QString& text, int wordCount, int visibleCount, bool listShown, AcceptKeys acceptKeys);

    /// Accept keys of a setting value: "enter" (default), "tab" or "tab_enter"
    static AcceptKeys getAcceptKeys(const QString& value);

    /// Setting value of the accept keys
    static QString getAcceptKeysValue(AcceptKeys acceptKeys);
};

}   // namespace pdfplugin

#endif // PREDICTIVEKEYMAP_H
