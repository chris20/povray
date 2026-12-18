//******************************************************************************
///
/// @file tests/windows/test_macros.cpp
///
/// Tests of the editor's keystroke macros in windows/cmedit/macros.cpp.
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

#include "cmedit/cmedit.h"
#include "cmedit/cscintilla.h"
#include "cmedit/keymap.h"

#include <string>

#include "check.h"

// A typed-text step is written as Text and the text in double quotes, with backslash, quote, newline and tab escaped
// as \\, \", \n and \t; MacroStepFromString reads it back to the same step.
TEST_GROUP (MacrosSmoke)
{
  MacroStep   step = { msText, -1, "a\"b\n", "", 0 } ;
  MacroStep   back = { msSci, 0, "", "", 0 } ;
  std::string problem ;
  CHECK_EQ (MacroStepToString (step), std::string ("Text \"a\\\"b\\n\"")) ;
  CHECK (MacroStepFromString (MacroStepToString (step).c_str (), &back, &problem)) ;
  CHECK_EQ (back.Kind, (int) msText) ;
  CHECK_EQ (back.Text, step.Text) ;
}
