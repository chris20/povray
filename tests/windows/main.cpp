//******************************************************************************
///
/// @file tests/windows/main.cpp
///
/// The test program's entry point: runs every registered test group, or only
/// those named on the command line, prints one line per group and a final
/// "RESULT n of m checks failed" line, and returns 1 if any check failed.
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
#include <crtdbg.h>
#include <stdlib.h>

#include <algorithm>
#include <exception>

#include "check.h"

using namespace povwintest ;

static bool ByName (const Group& a, const Group& b)
{
  return (strcmp (a.Name, b.Name) < 0) ;
}

// Count one failed check that belongs to no CHECK macro (a group that throws, checks nothing, is named twice or is
// asked for but does not exist), so that the run fails and the RESULT line says so.
static void FailRun (void)
{
  Count ().Checks++ ;
  Count ().Failures++ ;
}

static void RunGroup (const Group& g)
{
  long checks = Count ().Checks ;
  long failures = Count ().Failures ;
  long known = Count ().Known ;

  ContextText ().clear () ;
  KnownText ().clear () ;
  try
  {
    g.Function () ;
  }
  catch (const std::exception& e)
  {
    printf ("FAIL %s: group %s threw an exception: %s\n", g.File, g.Name, e.what ()) ;
    FailRun () ;
  }
  catch (...)
  {
    printf ("FAIL %s: group %s threw an exception\n", g.File, g.Name) ;
    FailRun () ;
  }
  if (Count ().Checks == checks)
  {
    printf ("FAIL %s: group %s made no checks\n", g.File, g.Name) ;
    FailRun () ;
  }
  if (!KnownText ().empty ())
  {
    printf ("FAIL %s: group %s ends with a KNOWN_DEFECT mark that no check follows: %s\n", g.File, g.Name, KnownText ().c_str ()) ;
    KnownText ().clear () ;
    FailRun () ;
  }
  checks = Count ().Checks - checks ;
  failures = Count ().Failures - failures ;
  known = Count ().Known - known ;
  printf ("%-6s %-28s %ld checks, %ld failed", failures == 0 ? "ok" : "FAILED", g.Name, checks, failures) ;
  if (known != 0)
    printf (", %ld known defects", known) ;
  printf ("\n") ;
  fflush (stdout) ;
}

int main (int argc, char *argv [])
{
  // A crash, an abort or a failed debug assertion must end the run with a message on the console, never with a
  // dialog box that waits for someone to close it.
  SetErrorMode (SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX) ;
  _set_abort_behavior (0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT) ;
  _CrtSetReportMode (_CRT_WARN, _CRTDBG_MODE_FILE) ;
  _CrtSetReportFile (_CRT_WARN, _CRTDBG_FILE_STDERR) ;
  _CrtSetReportMode (_CRT_ERROR, _CRTDBG_MODE_FILE) ;
  _CrtSetReportFile (_CRT_ERROR, _CRTDBG_FILE_STDERR) ;
  _CrtSetReportMode (_CRT_ASSERT, _CRTDBG_MODE_FILE) ;
  _CrtSetReportFile (_CRT_ASSERT, _CRTDBG_FILE_STDERR) ;

  std::vector<Group> groups = Groups () ;
  std::stable_sort (groups.begin (), groups.end (), ByName) ;

  if (argc == 2 && (strcmp (argv [1], "--list") == 0 || strcmp (argv [1], "/?") == 0 || strcmp (argv [1], "--help") == 0))
  {
    printf ("usage: %s [group ...]   runs the named groups, or all of them\n", argv [0]) ;
    for (size_t i = 0 ; i < groups.size () ; i++)
      printf ("  %s\n", groups [i].Name) ;
    return (0) ;
  }

  for (size_t i = 1 ; i < groups.size () ; i++)
  {
    if (strcmp (groups [i].Name, groups [i - 1].Name) == 0)
    {
      printf ("FAIL two groups are named %s: %s and %s\n", groups [i].Name, groups [i - 1].File, groups [i].File) ;
      FailRun () ;
    }
  }

  if (argc <= 1)
  {
    for (size_t i = 0 ; i < groups.size () ; i++)
      RunGroup (groups [i]) ;
  }
  else
  {
    for (int a = 1 ; a < argc ; a++)
    {
      bool found = false ;
      for (size_t i = 0 ; i < groups.size () ; i++)
      {
        if (strcmp (groups [i].Name, argv [a]) == 0)
        {
          RunGroup (groups [i]) ;
          found = true ;
        }
      }
      if (!found)
      {
        printf ("FAIL there is no group named %s (--list lists them)\n", argv [a]) ;
        FailRun () ;
      }
    }
  }

  // checks that failed under a KNOWN_DEFECT mark are listed above as KNOWN and do not fail the run
  if (Count ().Known != 0)
    printf ("KNOWN %ld checks fail as known defects of the product\n", Count ().Known) ;
  printf ("RESULT %ld of %ld checks failed\n", Count ().Failures, Count ().Checks) ;
  fflush (stdout) ;
  return (Count ().Failures == 0 ? 0 : 1) ;
}
