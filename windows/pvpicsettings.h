//******************************************************************************
///
/// @file windows/pvpicsettings.h
///
/// The window Picture Settings: size, output file, animation and files of the next render, and its line of options.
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

#ifndef POVRAY_WINDOWS_PVPICSETTINGS_H
#define POVRAY_WINDOWS_PVPICSETTINGS_H

namespace povwin
{

// The pages of the window, in the order of their tabs.
enum PictureSettingsPage { psLast = -1, psPicture, psAnimation, psFiles, psCount } ;

// Shows the window, for a page or for the one shown last, and waits for the user. The settings are taken over if the user wants
// that. True: a render is to start now with them, and the changed files in the editor are saved.
bool PictureSettings (HWND Owner, int Page) ;

}

#endif // POVRAY_WINDOWS_PVPICSETTINGS_H
