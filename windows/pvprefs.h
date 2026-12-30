//******************************************************************************
///
/// @file windows/pvprefs.h
///
/// The windows with the program's settings: the Preferences with their pages, and
/// Picture Settings with its own.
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

#ifndef POVRAY_WINDOWS_PVPREFS_H
#define POVRAY_WINDOWS_PVPREFS_H

#include <windows.h>

#include <functional>
#include <string>

namespace povwin
{

// The pages of the Preferences, in the order of their list and of the entries of the Options menu: the entry of a page
// sends CM_FIRSTPREFSPAGE and the page's number (pvcommands.h).
enum PreferencesPage
{
  ppLast = -1,                      // the page shown last
  ppGeneral, ppKeyboard, ppFiles,
  ppEditing, ppDisplay, ppColors, ppSaving, ppMacros, ppPrinting,
  ppRendering, ppRenderEnd, ppRenderWindow, ppUnderlay, ppMessages, ppInclude, ppPermissions,
  ppTools,
  ppCount
} ;

// The window with the settings, on one of its pages; it stays open beside the main window. If it is open already, it goes to
// that page and comes to the front.
void ShowPreferences (int Page) ;
// The same, at one setting: that one has the keyboard, and a frame around it until the user goes on. (A number from
// PrefControl, pvprefsdata.h, or the one of a control in a part of a page.)
void ShowPreferencesAt (int Control) ;

// Something that waits for an answer is opened from the Preferences: the main window waits too. Returns what Ask does; or 0 if
// the Preferences are gone by then, because the program ended meanwhile: then nothing of theirs is there any more.
int PreferencesAsk (const std::function<int (void)> &Ask) ;
// Yes or no, No being the choice that Enter takes. True only for the yes.
bool PreferencesQuestion (const std::string &Text, const char *Title) ;

// The main message loop gives every message to this. True: it was the window's, and has been handled, a key of the editor's
// commands among them. False: any other, and a key of the main window's commands, which its accelerators handle.
bool PreferencesMessage (MSG *Message) ;

}

#endif
