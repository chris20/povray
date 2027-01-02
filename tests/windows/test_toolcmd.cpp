//******************************************************************************
///
/// @file tests/windows/test_toolcmd.cpp
///
/// Tests of the command lines of the Tools menu.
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

#include "check.h"

// The rule (pvtoolcmd.h): % and a letter or digit in a tool's command stands for a value, %% for the character itself. The
// values are names of files and folders, and there may be several long ones.

using namespace povwin ;

namespace
{

std::string Value (char Letter)
{
  switch (Letter)
  {
    case 'S' :
         return ("D:\\my scenes\\lamps.pov") ;

    case '1' :
         return ("lamps.png") ;

    case 'L' :
         return (std::string (250, 'x')) ;
  }
  return ("") ;
}

}

TEST_GROUP (ToolCommand)
{
  CHECK_EQ (ToolCommandLine ("notepad.exe", Value), std::string ("notepad.exe")) ;
  CHECK_EQ (ToolCommandLine ("notepad.exe \"%s\"", Value), std::string ("notepad.exe \"D:\\my scenes\\lamps.pov\"")) ;
  CHECK_EQ (ToolCommandLine ("view %1 %S", Value), std::string ("view lamps.png D:\\my scenes\\lamps.pov")) ;

  // the character itself, a letter without a meaning, and nothing behind the last one
  CHECK_EQ (ToolCommandLine ("scale 50%% %1", Value), std::string ("scale 50% lamps.png")) ;
  CHECK_EQ (ToolCommandLine ("view %x%1", Value), std::string ("view lamps.png")) ;
  CHECK_EQ (ToolCommandLine ("scale 50%", Value), std::string ("scale 50%")) ;
  CHECK_EQ (ToolCommandLine ("%", Value), std::string ("%")) ;
  CHECK_EQ (ToolCommandLine ("", Value), std::string ()) ;

  // blanks in front of the command go, also when a value there was empty
  CHECK_EQ (ToolCommandLine ("  \tnotepad.exe  %1", Value), std::string ("notepad.exe  lamps.png")) ;
  CHECK_EQ (ToolCommandLine ("%x  notepad.exe", Value), std::string ("notepad.exe")) ;
}

TEST_GROUP (ToolCommandLong)
{
  // several long names in one command: nothing is cut
  CHECK_EQ (ToolCommandLine ("diff %l %l %l", Value).size (), size_t (4 + 3 * 251)) ;
  CHECK_EQ (ToolCommandLine ("diff %l %l %l end", Value).substr (4 + 3 * 251), std::string (" end")) ;

  // and the command after it is whole
  CHECK_EQ (ToolCommandLine ("notepad.exe \"%s\" %1", Value), std::string ("notepad.exe \"D:\\my scenes\\lamps.pov\" lamps.png")) ;
}
