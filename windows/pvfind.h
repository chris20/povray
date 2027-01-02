//******************************************************************************
///
/// @file windows/pvfind.h
///
/// The window that finds a command or a setting by words.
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

#ifndef POVRAY_WINDOWS_PVFIND_H
#define POVRAY_WINDOWS_PVFIND_H

#include <windows.h>

namespace povwin
{

// One field, and below it what the words in it find: commands of the menu bar, pages of the Preferences and single
// settings (pvsearch.h). Enter or a click carries out a command as if it had been chosen in its menu, and opens the
// Preferences at a page or at a setting. The window closes then, with Esc, and when another window of the program is used.

void ShowFindCommand (void) ;                       // opens it over the middle of the main window
bool FindCommandMessage (MSG *Message) ;            // for the main loop: true if the message was the window's and is done with

}

#endif
