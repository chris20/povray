//******************************************************************************
///
/// @file windows/cmedit/colorfile.h
///
/// The colors of the editor in a file of their own.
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

#ifndef POVRAY_WINDOWS_COLORFILE_H
#define POVRAY_WINDOWS_COLORFILE_H

#include <string>

#include "settings.h"

// The colors and text styles of the editor in a file of their own, to keep a set of them or to give it to somebody else. Such a file has the
// sections [Colours] and [Styles] of pvedit.ini, so the colors of a whole pvedit.ini can be read as well.

namespace povwin
{

// Both return why it could not be done, as a sentence for the user; an empty text says that it was.

// What the file does not say, or not in a way that can be read, is as at the first start. Without a single color in the file nothing is changed.
std::string ReadColorFile (const std::string &Name, CodemaxColors *Colors, CodemaxFontStyles *Styles) ;

// A file that is there is only replaced if it holds nothing else than colors.
std::string WriteColorFile (const std::string &Name, const CodemaxColors &Colors, const CodemaxFontStyles &Styles) ;

}

#endif // POVRAY_WINDOWS_COLORFILE_H
