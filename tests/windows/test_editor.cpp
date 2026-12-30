//******************************************************************************
///
/// @file tests/windows/test_editor.cpp
///
/// Tests of what the editor decides about its files and texts, without a window, in windows/cmedit.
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
#include "cmedit/editorinterface.h"

#include "check.h"

// ReloadStep (editorinterface.h) says what is done about a file when the program comes to the front: it compares the time
// the file had when it was read or saved with the one it has on the disk. A time of zero is a file that cannot be opened.

TEST_GROUP (EditorReloadStep)
{
  static const FILETIME none = { 0, 0 } ;
  static const FILETIME earlier = { 0x80000000, 31000000 } ;
  static const FILETIME later = { 0x00000001, 31000001 } ;
  enum { Never, Ask, Always } ;
  static const struct
  {
    const char  *What ;
    FILETIME    Known ;
    FILETIME    OnDisk ;
    bool        Modified ;
    TReloadStep Expected [3] ;                      // for Never, Ask and Always
  } cases [] =
  {
    { "the file is as it was",                                earlier, earlier, false, { rlNothing, rlNothing, rlNothing } },
    { "the file is as it was, the text has changes",          earlier, earlier, true,  { rlNothing, rlNothing, rlNothing } },
    { "another program has written it",                       earlier, later,   false, { rlNothing, rlAsk,     rlReload } },
    { "an older copy was put in its place",                   later,   earlier, false, { rlNothing, rlAsk,     rlReload } },
    { "written by another program, the text has changes",     earlier, later,   true,  { rlNothing, rlAsk,     rlAsk } },
    { "removed, or locked",                                   earlier, none,    false, { rlNothing, rlMissing, rlMissing } },
    { "removed, or locked, the text has changes",             earlier, none,    true,  { rlNothing, rlMissing, rlMissing } },
    { "never on the disk",                                    none,    none,    true,  { rlNothing, rlNothing, rlNothing } },
    { "was never on the disk, another program has made it",   none,    later,   false, { rlNothing, rlAsk,     rlReload } },
    { "the same, and the text has changes",                   none,    later,   true,  { rlNothing, rlAsk,     rlAsk } },
  } ;

  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    for (int setting = Never ; setting <= Always ; setting++)
    {
      CHECK_CONTEXT ("%s, setting %d", cases [i].What, setting) ;
      CHECK_EQ ((int) ReloadStep (setting, cases [i].Known, cases [i].OnDisk, cases [i].Modified), (int) cases [i].Expected [setting]) ;
    }
  }
}
