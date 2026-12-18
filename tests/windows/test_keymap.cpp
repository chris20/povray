//******************************************************************************
///
/// @file tests/windows/test_keymap.cpp
///
/// Tests of the editor's key map in windows/cmedit/keymap.cpp.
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

#include <commctrl.h>
#include <string>

#include "check.h"

// keymap.h: a key is written as its modifiers in the order Ctrl, Alt, Shift, each followed by '+', then the key
// ("Ctrl+F", "Alt+F3"); KeyFromString reads that form back into HOTKEYF_* modifiers and a virtual key.
TEST_GROUP (KeymapSmoke)
{
  BYTE        mods = 0 ;
  UINT        vk = 0 ;
  CHECK (KeyFromString ("Ctrl+Shift+F3", &mods, &vk)) ;
  CHECK_EQ ((int) mods, HOTKEYF_CONTROL | HOTKEYF_SHIFT) ;
  CHECK_EQ (vk, (UINT) VK_F3) ;
  CHECK_EQ (KeyToString (mods, vk), std::string ("Ctrl+Shift+F3")) ;
}
