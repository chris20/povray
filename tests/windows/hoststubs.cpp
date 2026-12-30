//******************************************************************************
///
/// @file tests/windows/hoststubs.cpp
///
/// The host functions the editor's sources (windows/cmedit) call, for the test
/// program, which links the editor without the rest of POV-Ray for Windows.
/// Each stub is inert: it returns false, 0, NULL or an empty value, and shows,
/// draws and writes nothing. The test program creates no window, so none of
/// them is reached by the tests of logic that needs none.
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

// The declarations come from the host's own header, so a stub whose signature drifts from the host's fails to compile.
#include "pvcommands.h"
#include "pvprefs.h"
#include "pvunderlaygui.h"
#include "cmedit/cmedit.h"
#include "cmedit/keymap.h"
#include "cmedit/menusupport.h"

// editorinterface.cpp calls PlaySound; the host gets winmm the same way (pvengine.cpp).
#pragma comment(lib, "winmm")

extern HMENU            hMainMenu ;                   // cmedit/editorinterface.cpp

// The render shown under the text of a pane (pvunderlaygui.cpp): off, so no window gets a function.

namespace povwin
{
// pvunderlaygui.cpp: a pane's Scintilla window was made. Does nothing.
void UnderlayPaneOpened (HWND, int) {}
// pvunderlaygui.cpp: a pane's Scintilla window goes. Does nothing.
void UnderlayPaneClosing (HWND) {}
// pvunderlaygui.cpp: a pane's colors were set. Does nothing.
void UnderlayPaneStyled (HWND, COLORREF, COLORREF) {}
// pvunderlaygui.cpp: a pane is about to paint. Does nothing.
void UnderlayPanePaint (HWND) {}
// pvunderlaygui.cpp: an editor window's file was named. Does nothing.
void UnderlayPaneFile (HWND, const char *) {}
// pvunderlaygui.cpp: an editor window's text changed. Does nothing.
void UnderlayPaneTextChanged (HWND) {}
// pvunderlaygui.cpp: the end of an editor window's text may have moved. Does nothing.
void UnderlayPaneTextMoved (HWND) {}
// pvunderlaygui.cpp: the editor laid its windows out again. Does nothing.
void UnderlayPanesMoved (void) {}

// pvprefs.cpp: shows the settings. Does nothing.
void ShowPreferences (int) {}
void ShowPreferencesAt (int) {}
int PreferencesAsk (const std::function<int (void)>&) { return (0) ; }
bool PreferencesQuestion (const std::string&, const char *) { return (false) ; }

// pvmenu.cpp: a right-click menu with the states of the menu bar, for which the program asks its main window. Here those
// of the editor are set.
HMENU ClickMenuNow (int Menu)
{
  SetMenuState () ;
  return (MakeClickMenu (Menu, hMainMenu, MenuKeyText)) ;
}
}
