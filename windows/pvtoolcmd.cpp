//******************************************************************************
///
/// @file windows/pvtoolcmd.cpp
///
/// The command line of a program in the Tools menu (see pvtoolcmd.h).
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

#include "pvtoolcmd.h"

#include <ctype.h>

namespace povwin
{

std::string ToolCommandLine (const std::string& Command, const std::function<std::string (char)>& Value)
{
  std::string           line ;

  for (size_t i = 0 ; i < Command.size () ; i++)
  {
    const char c = Command [i] ;

    if (c == '%' && i + 1 < Command.size ())
    {
      const char letter = Command [++i] ;

      if (letter == '%')
        line += letter ;
      else
        line += Value ((char) toupper ((unsigned char) letter)) ;
    }
    else if (!line.empty () || !isspace ((unsigned char) c))
      line += c ;
  }
  return (line) ;
}

}
