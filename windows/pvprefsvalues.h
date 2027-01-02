//******************************************************************************
///
/// @file windows/pvprefsvalues.h
///
/// The values behind the controls of the Preferences: how each is read, set, put back to
/// its default, and whether it can be used now.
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

#ifndef POVRAY_WINDOWS_PVPREFSVALUES_H
#define POVRAY_WINDOWS_PVPREFSVALUES_H

#include <windows.h>

#include <string>
#include <vector>

#include "pvprefsdata.h"

namespace povwin
{

// The value behind a control of the Preferences: a tick is 0 or 1 (turned round already where the tick means that the value
// is off), one of several the number of the choice, from 0. Where a command sets the same, that command is sent: so all it
// does besides happens too, and the two never differ. Everything is stored at once.

void PrefBeforeReading (void) ;                     // before the values of a page are read

int  PrefValue (const PrefRow &Row) ;               // the value in effect
bool PrefApply (const PrefRow &Row, int Value) ;    // false: it cannot be that
int  PrefDefault (const PrefRow &Row) ;             // what it is at the first start

// The slider for the strength of the picture is on its way: the picture follows it, and nothing is stored. When it has
// arrived, the strength is stored.
void PrefStrengthDragged (int Value) ;
void PrefStrengthDone (int Value) ;

bool PrefShown (const PrefRow &Row) ;               // whether this build has it
bool PrefEnabled (const PrefRow &Row) ;             // whether it can be used now

std::string PrefText (const PrefRow &Row) ;         // what a pkText shows

// The choices of a list that the table does not know (the cameras); none for any other. Windows takes its time to say which
// cameras there are: it is asked the first time, and then only with Ask.
std::vector<std::string> PrefChoices (const PrefRow &Row, bool Ask = false) ;

// A button was pressed. Owner is the window for what it opens. Returns the name of a file that is to be opened in the
// editor, for which the Preferences close first; "" if there is none.
std::string PrefPress (const PrefRow &Row, HWND Owner) ;

bool PrefCanRestore (int Page) ;                    // whether the page has defaults
void PrefRestore (int Page) ;                       // puts everything on it back to them; asks nothing

}

#endif
