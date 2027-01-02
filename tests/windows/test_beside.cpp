//******************************************************************************
///
/// @file tests/windows/test_beside.cpp
///
/// What the windows that stay open beside the main window have in common
/// (windows/pvbeside.h), tried with real controls that are never shown.
///
/// @copyright
/// @parblock
///
/// Persistence of Vision Ray Tracer ('POV-Ray') version 3.8.
/// Copyright 1991-2017 Persistence of Vision Raytracer Pty. Ltd.
///
/// POV-Ray is free software: you can redistribute it and/or modify
/// it under the terms of the GNU Affero General Public License as
/// published by the Free Software Foundation, either version 3 of the
/// License, or (at your option) any later version.
///
/// POV-Ray is distributed in the hope that it will be useful,
/// but WITHOUT ANY WARRANTY; without even the implied warranty of
/// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
/// GNU Affero General Public License for more details.
///
/// You should have received a copy of the GNU Affero General Public License
/// along with this program.  If not, see <http://www.gnu.org/licenses/>.
///
/// ----------------------------------------------------------------------------
///
/// POV-Ray is based on the popular DKB raytracer version 2.12.
/// DKBTrace was originally written by David K. Buck.
/// DKBTrace Ver 2.0-2.12 were written by David K. Buck & Aaron A. Collins.
///
/// @endparblock
///
//******************************************************************************

#include <windows.h>
#include <commctrl.h>

#include "pvbeside.h"

#include "check.h"

using namespace povwin ;

namespace
{

// one of each kind of control the two windows have, in a parent that is never shown
class Controls
{
  public:
    Controls () :
      m_Parent (CreateWindowEx (0, "Static", "", WS_OVERLAPPEDWINDOW, 0, 0, 300, 300, NULL, NULL, GetModuleHandle (NULL), NULL))
    {
      InitCommonControls () ;
      Button = Make ("Button", BS_PUSHBUTTON) ;
      CheckBox = Make ("Button", BS_AUTOCHECKBOX) ;
      RadioButton = Make ("Button", BS_AUTORADIOBUTTON | BS_PUSHLIKE) ;
      Slider = Make (TRACKBAR_CLASS, 0) ;
      Number = Make ("Edit", ES_NUMBER) ;
      Files = Make ("ListBox", LBS_NOTIFY | LBS_HASSTRINGS) ;
      List = Make ("ComboBox", CBS_DROPDOWNLIST) ;
      SendMessage (List, CB_ADDSTRING, 0, (LPARAM) "Off") ;
      SendMessage (List, CB_ADDSTRING, 0, (LPARAM) "Both") ;
    }
    ~Controls () { DestroyWindow (m_Parent) ; }

    HWND      Button ;
    HWND      CheckBox ;
    HWND      RadioButton ;
    HWND      Slider ;
    HWND      Number ;
    HWND      Files ;
    HWND      List ;

  private:
    HWND      m_Parent ;

    HWND Make (const char *Class, DWORD Style)
    {
      return (CreateWindowEx (0, Class, "", WS_CHILD | WS_TABSTOP | Style, 0, 0, 100, 100, m_Parent, NULL, GetModuleHandle (NULL), NULL)) ;
    }

    Controls (const Controls&) ;
    void operator= (const Controls&) ;
} ;

// what the window is told about a message for one of its controls
bool Astray (HWND Window, UINT Kind, WPARAM Key)
{
  MSG         m = {} ;

  m.hwnd = Window ;
  m.message = Kind ;
  m.wParam = Key ;
  m.lParam = 1 ;
  return (TypedAstray (&m)) ;
}

// a letter as the keyboard sends it: the key first, which is never held back (the character is made of it), then the character
bool Letter (HWND Window, char Character)
{
  CHECK (!Astray (Window, WM_KEYDOWN, VkKeyScan (Character) & 0xff)) ;
  return (Astray (Window, WM_CHAR, (BYTE) Character)) ;
}

}
// end of the anonymous namespace

TEST_GROUP (TypedAstrayLetters)
{
  Controls              c ;
  struct
  {
    const char          *Name ;
    HWND                Window ;
    bool                Astray ;              // nothing there takes a letter
  } const cases [] =
  {
    { "a button",                               c.Button,       true },
    { "a check box",                            c.CheckBox,     true },
    { "a radio button that looks like a button", c.RadioButton, true },
    { "a slider",                               c.Slider,       true },
    // as long as it is closed, a letter would choose another row at once
    { "a list that drops down, closed",         c.List,         true },
    { "a field for a number",                   c.Number,       false },
    { "a list box",                             c.Files,        false },
  } ;

  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    CHECK_CONTEXT ("%s", cases [i].Name) ;
    CHECK (cases [i].Window != NULL) ;
    // what a line of a scene begins with, digits, and a letter beyond ASCII
    for (const char *s = "#declareX5{\xe4" ; *s != '\0' ; s++)
    {
      CHECK_CONTEXT ("%s, character %d", cases [i].Name, (int) (BYTE) *s) ;
      CHECK_EQ (Letter (cases [i].Window, *s), cases [i].Astray) ;
    }
    // Enter, Tab and Esc are the window's, and a key with Ctrl gives a character like these
    for (const char *s = "\r\t\x1b\x13" ; *s != '\0' ; s++)
    {
      CHECK_CONTEXT ("%s, character %d", cases [i].Name, (int) (BYTE) *s) ;
      CHECK (!Astray (cases [i].Window, WM_CHAR, (BYTE) *s)) ;
    }
    // with Alt it is the letter of a label
    CHECK_CONTEXT ("%s, other messages", cases [i].Name) ;
    CHECK (!Astray (cases [i].Window, WM_SYSCHAR, 'b')) ;
    CHECK (!Astray (cases [i].Window, WM_KEYUP, 'B')) ;
    CHECK (!Astray (cases [i].Window, WM_TIMER, 'B')) ;
  }
  CHECK (!TypedAstray (NULL)) ;
}

TEST_GROUP (TypedAstraySpace)
{
  Controls              c ;
  HWND                  buttons [] = { c.Button, c.CheckBox, c.RadioButton } ;
  // what shows that the user means the window again
  struct
  {
    const char          *Name ;
    UINT                Message ;
    WPARAM              Key ;
  } const meant [] =
  {
    { "Tab",            WM_KEYDOWN,       VK_TAB },
    { "an arrow key",   WM_KEYDOWN,       VK_RIGHT },
    { "Enter",          WM_KEYDOWN,       VK_RETURN },
    { "Esc",            WM_KEYDOWN,       VK_ESCAPE },
    { "Alt",            WM_SYSKEYDOWN,    VK_MENU },
    { "a click",        WM_LBUTTONDOWN,   MK_LBUTTON },
    { "a click on the title bar", WM_NCLBUTTONDOWN, HTCAPTION },
  } ;

  for (size_t i = 0 ; i < sizeof (buttons) / sizeof (buttons [0]) ; i++)
  {
    CHECK_CONTEXT ("control %d", (int) i) ;
    // Space presses the button that has the keyboard ...
    CHECK (!Astray (buttons [i], WM_KEYDOWN, VK_SPACE)) ;
    CHECK (!Astray (buttons [i], WM_KEYDOWN, VK_SPACE)) ;
    // ... but not within a text: "box {", "Sphere (1)", with Shift and Caps Lock in between
    CHECK (Letter (buttons [i], 'b')) ;
    CHECK (Astray (buttons [i], WM_KEYDOWN, VK_SPACE)) ;
    CHECK (Astray (buttons [i], WM_KEYDOWN, VK_SPACE)) ;
    CHECK (!Astray (buttons [i], WM_KEYDOWN, VK_SHIFT)) ;
    CHECK (Letter (buttons [i], '{')) ;
    CHECK (!Astray (buttons [i], WM_KEYDOWN, VK_SHIFT)) ;
    CHECK (!Astray (buttons [i], WM_KEYDOWN, VK_CAPITAL)) ;
    CHECK (Astray (buttons [i], WM_KEYDOWN, VK_SPACE)) ;
    // the letter was typed there, not at another control
    CHECK (!Astray (c.Slider, WM_KEYDOWN, VK_SPACE)) ;
    for (size_t k = 0 ; k < sizeof (meant) / sizeof (meant [0]) ; k++)
    {
      CHECK_CONTEXT ("control %d, %s", (int) i, meant [k].Name) ;
      CHECK (Letter (buttons [i], 'b')) ;
      CHECK (Astray (buttons [i], WM_KEYDOWN, VK_SPACE)) ;
      CHECK (!Astray (buttons [i], meant [k].Message, meant [k].Key)) ;
      CHECK (!Astray (buttons [i], WM_KEYDOWN, VK_SPACE)) ;
    }
    // a letter that another control has taken in between: the program had moved the keyboard there and back
    CHECK_CONTEXT ("control %d, a letter for the list of files", (int) i) ;
    CHECK (Letter (buttons [i], 'b')) ;
    CHECK (!Letter (c.Files, 'b')) ;
    CHECK (!Astray (buttons [i], WM_KEYDOWN, VK_SPACE)) ;
  }
  // where text is taken, Space is text
  CHECK (!Letter (c.Files, 'b')) ;
  CHECK (!Astray (c.Files, WM_KEYDOWN, VK_SPACE)) ;
}
