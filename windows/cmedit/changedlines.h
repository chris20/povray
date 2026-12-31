//******************************************************************************
///
/// @file windows/cmedit/changedlines.h
///
/// Where the lines of a text are after another program has changed it.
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

#ifndef POVRAY_WINDOWS_CMEDIT_CHANGEDLINES_H
#define POVRAY_WINDOWS_CMEDIT_CHANGEDLINES_H

#include <string>
#include <vector>

struct TLineNow
{
  int         Line ;                                // its number now, from 0; of a line that is gone that of the one in its place
  bool        Gone ;
} ;

// For each line of a text its place in the text that has come after it. A line that has another text now, but the same neighbours,
// counts as the same line, and so does one whose blanks or line end have changed.
std::vector<TLineNow> LinesNow (const std::string &Before, const std::string &Now) ;

#endif
