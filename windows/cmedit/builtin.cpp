//******************************************************************************
///
/// @file windows/cmedit/builtin.cpp
///
/// The files that are built into the program, in the editor.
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

#include "cmedit.h"
#include "builtin.h"

static const char             Prefix [] = "<builtin>/" ;
static const size_t           PrefixLength = sizeof (Prefix) - 1 ;
static const BuiltinFiles     *Files ;

void SetBuiltinFiles (const BuiltinFiles *files)
{
  Files = files ;
}

bool IsBuiltinName (LPCSTR FileName)
{
  return (strncmp (FileName, Prefix, PrefixLength) == 0) ;
}

std::string BuiltinName (LPCSTR FileName)
{
  return (std::string (Prefix) + FileName) ;
}

bool ReadBuiltinFile (std::string &Name, std::string &Text)
{
  // a tab's name has room for _MAX_PATH characters
  return (Files != NULL && IsBuiltinName (Name.c_str ()) && Files->Read (Name, Text) && Name.size () < _MAX_PATH) ;
}

bool IsBuiltinInclude (LPCSTR FileName)
{
  if (Files == NULL || !IsBuiltinName (FileName))
    return (false) ;
  std::vector<std::string> names = Files->List () ;
  for (size_t i = 0 ; i < names.size () ; i++)
    if (_stricmp (names [i].c_str (), FileName + PrefixLength) == 0)
      return (true) ;
  return (false) ;
}
