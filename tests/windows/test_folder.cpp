//******************************************************************************
///
/// @file tests/windows/test_folder.cpp
///
/// Tests of opening folders in the user's own file manager (windows/pvfolder.h).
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

#include "pvfolder.h"

#include "check.h"

// The rule (pvfolder.h): a folder is opened with its default action, never with the action named "open", and its name
// goes to the shell with backslashes only and one at the end. A file is shown selected in its folder; only when the
// shell cannot do that is the folder opened alone, and only when that fails too is the user told. The caller does not
// wait for any of it unless it asks to. Neither the shell nor the user is asked here: three functions of the test's own
// write down what they were called with.

using namespace povwin ;

namespace
{

const DWORD             LongEnough = 20000 ;    // milliseconds; no test takes that long unless something is wrong

std::wstring            Asked ;
DWORD                   AskedOn ;               // the thread that asked
bool                    OpenAnswer ;
bool                    SelectAnswer ;
HANDLE                  GoOn ;                  // not NULL: the shell is busy until this event is set ...
HANDLE                  Finished ;              // ... and then sets this one

bool TestOpen (HWND, const wchar_t *Action, const wchar_t *Folder)
{
  Asked += std::wstring (L"open (") + (Action == NULL ? L"default" : Action) + L") " + Folder + L" | " ;
  AskedOn = GetCurrentThreadId () ;
  return (OpenAnswer) ;
}

bool TestSelect (const wchar_t *File)
{
  if (GoOn != NULL)
    WaitForSingleObject (GoOn, 1000) ;          // not for ever: a caller that waits for this could never set it
  Asked += std::wstring (L"select ") + File + L" | " ;
  AskedOn = GetCurrentThreadId () ;
  if (Finished != NULL)
    SetEvent (Finished) ;
  return (SelectAnswer) ;
}

void TestTell (HWND, const wchar_t *Folder)
{
  Asked += std::wstring (L"tell ") + Folder + L" | " ;
}

// the test's functions in the place of the real ones, for as long as it lives
class TestShell
{
  public:
    TestShell (bool Open, bool Select) : m_Kept (TheFolderShell)
    {
      Asked.clear () ;
      AskedOn = 0 ;
      OpenAnswer = Open ;
      SelectAnswer = Select ;
      TheFolderShell.Open = TestOpen ;
      TheFolderShell.Select = TestSelect ;
      TheFolderShell.Tell = TestTell ;
    }
    ~TestShell ()
    {
      TheFolderShell = m_Kept ;
    }

  private:
    FolderShell         m_Kept ;
} ;

}

TEST_GROUP (FolderNameForTheShell)
{
  CHECK_EQ (FolderForShell (L"C:\\Scenes"), L"C:\\Scenes\\") ;
  CHECK_EQ (FolderForShell (L"C:\\Scenes\\"), L"C:\\Scenes\\") ;
  CHECK_EQ (FolderForShell (L"C:/Scenes/Glass"), L"C:\\Scenes\\Glass\\") ;
  CHECK_EQ (FolderForShell (L"C:/Scenes/"), L"C:\\Scenes\\") ;
  CHECK_EQ (FolderForShell (L"\\\\server\\share"), L"\\\\server\\share\\") ;
  CHECK_EQ (FolderForShell (L"C:\\"), L"C:\\") ;
  CHECK_EQ (FolderForShell (L""), L"") ;
}

TEST_GROUP (FolderThatAFileIsIn)
{
  CHECK_EQ (FolderOfFile (L"C:\\Scenes\\lamps.pov"), L"C:\\Scenes\\") ;
  CHECK_EQ (FolderOfFile (L"C:/Scenes/lamps.pov"), L"C:\\Scenes\\") ;
  CHECK_EQ (FolderOfFile (L"C:\\Scenes/Glass\\lamps.pov"), L"C:\\Scenes\\Glass\\") ;
  CHECK_EQ (FolderOfFile (L"C:\\lamps.pov"), L"C:\\") ;
  CHECK_EQ (FolderOfFile (L"\\\\server\\share\\lamps.pov"), L"\\\\server\\share\\") ;
  CHECK_EQ (FolderOfFile (L"lamps.pov"), L"") ;
  CHECK_EQ (FolderOfFile (L""), L"") ;
}

TEST_GROUP (FolderOpensWithItsDefaultAction)
{
  TestShell             shell (true, true) ;

  OpenFolder (NULL, "C:\\Scenes", LongEnough) ;
  CHECK_EQ (Asked, L"open (default) C:\\Scenes\\ | ") ;

  // it cannot be opened: the user is told which one
  Asked.clear () ;
  OpenAnswer = false ;
  OpenFolder (NULL, "C:/Scenes", LongEnough) ;
  CHECK_EQ (Asked, L"open (default) C:\\Scenes\\ | tell C:\\Scenes\\ | ") ;

  // nothing is asked for a name that is not there: the shell would open some folder of its own choice
  Asked.clear () ;
  OpenAnswer = true ;
  OpenFolder (NULL, "", LongEnough) ;
  OpenFolder (NULL, NULL, LongEnough) ;
  CHECK_EQ (Asked, L"") ;
}

TEST_GROUP (FolderShowsAFileSelected)
{
  TestShell             shell (true, true) ;

  ShowFileInFolder (NULL, "C:/Scenes/lamps.pov", LongEnough) ;
  CHECK_EQ (Asked, L"select C:\\Scenes\\lamps.pov | ") ;

  // the file is gone: its folder alone, again with the default action
  Asked.clear () ;
  SelectAnswer = false ;
  ShowFileInFolder (NULL, "C:\\Scenes\\gone.pov", LongEnough) ;
  CHECK_EQ (Asked, L"select C:\\Scenes\\gone.pov | open (default) C:\\Scenes\\ | ") ;

  // the folder is gone as well
  Asked.clear () ;
  OpenAnswer = false ;
  ShowFileInFolder (NULL, "C:\\Scenes\\gone.pov", LongEnough) ;
  CHECK_EQ (Asked, L"select C:\\Scenes\\gone.pov | open (default) C:\\Scenes\\ | tell C:\\Scenes\\ | ") ;

  // no folder in the name, and no name at all
  Asked.clear () ;
  OpenAnswer = SelectAnswer = true ;
  ShowFileInFolder (NULL, "lamps.pov", LongEnough) ;
  ShowFileInFolder (NULL, "", LongEnough) ;
  ShowFileInFolder (NULL, NULL, LongEnough) ;
  CHECK_EQ (Asked, L"") ;
}

TEST_GROUP (FolderDoesNotKeepTheCaller)
{
  TestShell             shell (true, true) ;

  GoOn = CreateEvent (NULL, TRUE, FALSE, NULL) ;
  Finished = CreateEvent (NULL, TRUE, FALSE, NULL) ;

  // back while the shell is still busy
  ShowFileInFolder (NULL, "C:\\Scenes\\lamps.pov") ;
  CHECK_EQ (WaitForSingleObject (Finished, 0), (DWORD) WAIT_TIMEOUT) ;
  SetEvent (GoOn) ;
  CHECK_EQ (WaitForSingleObject (Finished, LongEnough), (DWORD) WAIT_OBJECT_0) ;
  CHECK_EQ (Asked, L"select C:\\Scenes\\lamps.pov | ") ;
  CHECK (AskedOn != 0 && AskedOn != GetCurrentThreadId ()) ;

  // a caller that waits gives up when its time is over
  ResetEvent (GoOn) ;
  ResetEvent (Finished) ;
  ShowFileInFolder (NULL, "C:\\Scenes\\lamps.pov", 10) ;
  CHECK_EQ (WaitForSingleObject (Finished, 0), (DWORD) WAIT_TIMEOUT) ;
  SetEvent (GoOn) ;
  CHECK_EQ (WaitForSingleObject (Finished, LongEnough), (DWORD) WAIT_OBJECT_0) ;

  CloseHandle (GoOn) ;
  CloseHandle (Finished) ;
  GoOn = Finished = NULL ;
}

TEST_GROUP (FolderNamesInTheCodePageOfWindows)
{
  // the program's names are in Windows' code page; a letter outside ASCII must arrive as that letter
  TestShell             shell (true, true) ;
  const wchar_t         wide [] = L"C:\\Szenen f\u00fcr B\u00e4lle\\" ;
  char                  narrow [64] ;
  BOOL                  lost = FALSE ;                  // whether this code page lacks a letter; UTF-8 has them all
  bool                  utf8 = GetACP () == CP_UTF8 ;

  int n = WideCharToMultiByte (CP_ACP, utf8 ? 0 : WC_NO_BEST_FIT_CHARS, wide, -1, narrow, sizeof (narrow), NULL, utf8 ? NULL : &lost) ;
  CHECK (n > 0) ;
  if (!lost)
  {
    OpenFolder (NULL, narrow, LongEnough) ;
    CHECK_EQ (Asked, std::wstring (L"open (default) ") + wide + L" | ") ;
  }
}
