//******************************************************************************
///
/// @file windows/pvprefsparts.h
///
/// The lists with their buttons on the pages of the Preferences.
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

#ifndef POVRAY_WINDOWS_PVPREFSPARTS_H
#define POVRAY_WINDOWS_PVPREFSPARTS_H

#include <windows.h>

namespace povwin
{

// A list with its buttons on a page of the Preferences is a dialog of its own in pvengine.rc, a visible child window of the
// page. Those that belong to the program are here, those of the editor in cmedit\options.h; all of them show what is set
// now when they get WM_PARTREFRESH.

HWND PreferencesPart (int Dialog, HWND Parent) ;    // of whichever of them it is; NULL if there is no such part

}

#endif
