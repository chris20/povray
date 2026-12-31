//******************************************************************************
///
/// @file windows/pvshutdown.cpp
///
/// The reason that Windows shows while the program keeps it from shutting down.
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

#include <string>
#include <vector>

#include "pvfilename.h"
#include "pvshutdown.h"

namespace povwin
{

std::string WhyNotYet (bool Rendering, bool Saving, const std::vector<std::string> &Unsaved)
{
  if (Rendering)
    return ("A render is running.") ;
  if (Saving)
    return ("A window for saving a file is open.") ;
  if (Unsaved.empty ())
    return ("") ;
  if (Unsaved.size () > 1)
    return (std::to_string (Unsaved.size ()) + " files have changes that are not saved.") ;
  std::string name = Unsaved [0] ;
  if (name.size () > 60)
    name = name.substr (0, 57) + "..." ;
  return ("'" + name + "' has changes that are not saved.") ;
}

void SetShutdownReason (HWND Window, const std::string &Reason)
{
  ShutdownBlockReasonDestroy (Window) ;
  if (!Reason.empty ())
    ShutdownBlockReasonCreate (Window, WideText (Reason.c_str ()).c_str ()) ;
}

} // namespace povwin
