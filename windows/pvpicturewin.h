//******************************************************************************
///
/// @file windows/pvpicturewin.h
///
/// A picture file shown in a window of its own (File > Open Picture).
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

#ifndef PVPICTUREWIN_H_INCLUDED
#define PVPICTUREWIN_H_INCLUDED

#include <windows.h>

namespace povwin
{

// All of these are for the UI thread.

// Shows an OpenEXR, Radiance HDR or PNG file in a window of its own, in front of the render window (pvrenderwin.h). False when
// it cannot be shown, or while a render runs: a message box of Owner's has said why.
bool ShowPictureFile (const wchar_t *Path, HWND Owner) ;
// whether this is the name of a file that ShowPictureFile() shows, by its extension
bool IsPictureFile (const char *Name) ;
// CM_OPENPICTURE asks for a file and shows it; the other CM_PICTURE... commands change the exposure of a picture that is shown,
// and the zoom of the window in front, a picture's or a render's
void PictureCommand (int id) ;

}

#endif
