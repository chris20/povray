//******************************************************************************
///
/// @file tests/windows/test_settings.cpp
///
/// Tests of the editor's settings text and files in windows/cmedit/settings.cpp.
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
#include "cmedit/settings.h"

#include <string>

#include "check.h"

// settings.h: CentiPointsToText writes hundredths of a point without trailing zeros (825 -> "8.25", 1200 -> "12"),
// CentiPointsFromText reads them back, ColourToText writes "#RRGGBB".
TEST_GROUP (SettingsSmoke)
{
  CHECK_EQ (std::string (CentiPointsToText (825)), std::string ("8.25")) ;
  CHECK_EQ (std::string (CentiPointsToText (1200)), std::string ("12")) ;
  CHECK_EQ (CentiPointsFromText ("8.25", -1), 825) ;
  CHECK_EQ (std::string (ColourToText (RGB (0x12, 0x34, 0x56))), std::string ("#123456")) ;
}
