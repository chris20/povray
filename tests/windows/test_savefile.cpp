//******************************************************************************
///
/// @file tests/windows/test_savefile.cpp
///
/// Unit tests for how a text gets into its file (windows/cmedit/savefile.cpp), above all while somebody reads that file.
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

#include <algorithm>
#include <string>
#include <vector>

#include "check.h"
#include "cmedit/cmedit.h"
#include "cmedit/savefile.h"

namespace
{

const DWORD Engine = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE ;   // how POV-Ray itself opens what it reads

// a folder of its own; what is in it goes at its end
class Folder
{
public:
  Folder ()
  {
    static int  n ;
    char        base [MAX_PATH] ;

    CHECK (GetTempPath (sizeof (base), base) != 0) ;
    Root = std::string (base) + "povwintests-save-" + std::to_string (GetCurrentProcessId ()) + "-" + std::to_string (++n) ;
    CHECK (CreateDirectory (Root.c_str (), NULL)) ;
  }

  ~Folder ()
  {
    for (const std::string &name : Names ())
    {
      SetFileAttributes (Name (name).c_str (), FILE_ATTRIBUTE_NORMAL) ;
      CHECK (DeleteFile (Name (name).c_str ())) ;
    }
    CHECK (RemoveDirectory (Root.c_str ())) ;
  }

  std::string Name (const std::string &File) const { return (Root + "\\" + File) ; }

  std::string Put (const std::string &File, const std::string &Text) const
  {
    HANDLE      h = CreateFile (Name (File).c_str (), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL) ;
    DWORD       wrote = 0 ;

    CHECK (h != INVALID_HANDLE_VALUE && WriteFile (h, Text.data (), (DWORD) Text.size (), &wrote, NULL) && wrote == Text.size ()) ;
    CloseHandle (h) ;
    return (Name (File)) ;
  }

  std::vector<std::string> Names (void) const
  {
    std::vector<std::string>    names ;
    WIN32_FIND_DATA             found ;
    HANDLE                      h = FindFirstFile (Name ("*").c_str (), &found) ;

    if (h == INVALID_HANDLE_VALUE)
      return (names) ;
    do
      if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
        names.push_back (found.cFileName) ;
    while (FindNextFile (h, &found)) ;
    FindClose (h) ;
    std::sort (names.begin (), names.end ()) ;
    return (names) ;
  }

  // everything that is here
  std::string All (void) const ;

private:
  std::string   Root ;
} ;

// somebody who has a file open for reading
class Reader
{
public:
  Reader (const std::string &Name, DWORD Share) : h (CreateFile (Name.c_str (), GENERIC_READ, Share, NULL, OPEN_EXISTING, 0, NULL)) { }
  ~Reader () { Close () ; }

  bool Has (void) const { return (h != INVALID_HANDLE_VALUE) ; }

  void Close (void)
  {
    if (Has ())
      CloseHandle (h) ;
    h = INVALID_HANDLE_VALUE ;
  }

  std::string Read (void) const
  {
    char        text [200] ;
    DWORD       n = 0 ;

    return (ReadFile (h, text, sizeof (text), &n, NULL) ? std::string (text, n) : "cannot be read") ;
  }

  // all of a longer one
  std::string Whole (void) const
  {
    std::string text (GetFileSize (h, NULL), '\0') ;
    DWORD       n = 0 ;

    return (!text.empty () && ReadFile (h, &text [0], (DWORD) text.size (), &n, NULL) ? text.substr (0, n) : "") ;
  }

  // a part to which nobody can write until Close, while everybody can read it
  bool Lock (DWORD At, DWORD Length) const
  {
    OVERLAPPED  from = { 0 } ;

    from.Offset = At ;
    return (LockFileEx (h, LOCKFILE_FAIL_IMMEDIATELY, 0, Length, 0, &from) != 0) ;
  }

private:
  HANDLE        h ;
} ;

std::string Folder::All (void) const
{
  std::string   all ;

  for (const std::string &name : Names ())
    all += (all.empty () ? "" : ", ") + name + "=" + Reader (Name (name), Engine).Read () ;
  return (all) ;
}

bool Write (const std::string &Name, const std::string &Text)
{
  return (WriteTextFile (Name.c_str (), Text.data (), (DWORD) Text.size ())) ;
}

} // namespace

TEST_GROUP (SaveWritesText)
{
  Folder        folder ;
  const std::string name = folder.Name ("scene.pov") ;

  CHECK (Write (name, "a new file")) ;
  CHECK_EQ (folder.All (), std::string ("scene.pov=a new file")) ;
  CHECK (Write (name, "shorter")) ;
  CHECK_EQ (folder.All (), std::string ("scene.pov=shorter")) ;
  CHECK (Write (name, std::string ("with a\0 in it", 13))) ;
  CHECK_EQ (folder.All (), "scene.pov=" + std::string ("with a\0 in it", 13)) ;
  CHECK (Write (name, "")) ;
  CHECK_EQ (folder.All (), std::string ("scene.pov=")) ;

  CHECK (!Write (folder.Name ("no such folder\\scene.pov"), "text")) ;
  CHECK_EQ (GetLastError (), (DWORD) ERROR_PATH_NOT_FOUND) ;
  CHECK (Write (name, "as it was")) ;
  CHECK (SetFileAttributes (name.c_str (), FILE_ATTRIBUTE_READONLY)) ;
  CHECK (!Write (name, "text")) ;
  CHECK_EQ (GetLastError (), (DWORD) ERROR_ACCESS_DENIED) ;
  CHECK_EQ (folder.All (), std::string ("scene.pov=as it was")) ;
}

// A text that cannot be written costs nothing of what the file has. The disk can be full, for instance. Here somebody has locked a few bytes of the file,
// so that only what stands before them can be written.

TEST_GROUP (SaveFailsWithoutLoss)
{
  const size_t  mb = 1 << 20 ;
  Folder        folder ;
  std::string   old ;

  while (old.size () < 3 * mb)
    old += std::to_string (old.size ()) + "\r\n" ;
  const std::string name = folder.Put ("scene.pov", old) ;
  Reader        reader (name, FILE_SHARE_READ | FILE_SHARE_WRITE) ;

  CHECK (reader.Has () && reader.Lock (2 * mb + 100, 10)) ;
  for (size_t length : { 2 * mb + 105, old.size (), 5 * mb })
  {
    CHECK_CONTEXT ("a text of %u bytes", (unsigned) length) ;
    CHECK (!Write (name, std::string (length, 'n'))) ;
    CHECK_EQ (GetLastError (), (DWORD) ERROR_LOCK_VIOLATION) ;
    CHECK_EQ (Reader (name, Engine).Whole ().size (), old.size ()) ;
    CHECK (Reader (name, Engine).Whole () == old) ;
  }
}

// The scene is saved while it is parsed: the render goes on with what it had. Others may not let go of the file.

TEST_GROUP (SaveFileInUse)
{
  static const struct
  {
    const char  *Who ;
    DWORD       Share ;
    bool        Written ;
    const char  *Reads ;                // what is found by the one who has it open; NULL: that is his affair
  } cases [] =
  {
    { "POV-Ray itself",                               Engine,                              true,  "old" },
    { "somebody who lets others delete, not write",   FILE_SHARE_READ | FILE_SHARE_DELETE, true,  "old" },
    { "somebody who lets others write, as fopen",     FILE_SHARE_READ | FILE_SHARE_WRITE,  true,  NULL },
    { "somebody who lets others read, nothing else",  FILE_SHARE_READ,                     false, "old" },
    { "somebody who wants it alone",                  0,                                   false, "old" },
  } ;

  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    Folder      folder ;
    Reader      reader (folder.Put ("scene.pov", "old"), cases [i].Share) ;

    CHECK_CONTEXT ("read by %s", cases [i].Who) ;
    CHECK (reader.Has ()) ;
    for (const char *text : { "the new text", "and a newer one" })
    {
      const bool  written = Write (folder.Name ("scene.pov"), text) ;
      const DWORD error = GetLastError () ;
      CHECK_EQ (written, cases [i].Written) ;
      if (!written)
        CHECK_EQ (error, (DWORD) ERROR_SHARING_VIOLATION) ;
    }
    if (cases [i].Reads != NULL)
      CHECK_EQ (reader.Read (), std::string (cases [i].Reads)) ;
    reader.Close () ;
    CHECK_EQ (folder.All (), std::string (cases [i].Written ? "scene.pov=and a newer one" : "scene.pov=old")) ;
  }

  CHECK_CONTEXT ("two renders, each with the text of its beginning") ;
  Folder        folder ;
  Reader        first (folder.Put ("scene.pov", "one"), Engine) ;
  CHECK (Write (folder.Name ("scene.pov"), "two")) ;
  Reader        second (folder.Name ("scene.pov"), Engine) ;
  CHECK (Write (folder.Name ("scene.pov"), "three")) ;
  CHECK_EQ (first.Read () + second.Read (), std::string ("onetwo")) ;
  first.Close () ;
  second.Close () ;
  CHECK_EQ (folder.All (), std::string ("scene.pov=three")) ;
}

// What a file has is moved aside, as .bak in place of an older one, before another text takes its name. If that text cannot be
// written it comes back.

TEST_GROUP (SaveMovesToBackup)
{
  Folder        folder ;
  std::string   file = folder.Put ("scene.pov", "new") ;
  std::string   older = folder.Put ("scene.pov.bak", "older") ;

  CHECK_CONTEXT ("there is no such file") ;
  CHECK (MoveToBackup (folder.Name ("other.pov").c_str ()) == bkNoFile) ;
  CHECK_EQ (folder.All (), std::string ("scene.pov=new, scene.pov.bak=older")) ;

  CHECK_CONTEXT ("it must not be changed") ;
  CHECK (SetFileAttributes (file.c_str (), FILE_ATTRIBUTE_READONLY)) ;
  CHECK (MoveToBackup (file.c_str ()) == bkReadOnly) ;
  CHECK_EQ (folder.All (), std::string ("scene.pov=new, scene.pov.bak=older")) ;
  CHECK (SetFileAttributes (file.c_str (), FILE_ATTRIBUTE_NORMAL)) ;

  CHECK_CONTEXT ("the backup must not be changed") ;
  CHECK (SetFileAttributes (older.c_str (), FILE_ATTRIBUTE_READONLY)) ;
  CHECK (MoveToBackup (file.c_str ()) == bkFailed) ;
  CHECK_EQ (GetLastError (), (DWORD) ERROR_ACCESS_DENIED) ;
  CHECK_EQ (folder.All (), std::string ("scene.pov=new, scene.pov.bak=older")) ;
  CHECK (SetFileAttributes (older.c_str (), FILE_ATTRIBUTE_NORMAL)) ;

  CHECK_CONTEXT ("a folder has the name of the backup") ;
  CHECK (DeleteFile (older.c_str ()) && CreateDirectory (older.c_str (), NULL)) ;
  CHECK (MoveToBackup (file.c_str ()) == bkFailed) ;
  CHECK (GetLastError () != 0) ;
  CHECK_EQ (folder.All (), std::string ("scene.pov=new")) ;
  CHECK (RemoveDirectory (older.c_str ())) ;
  folder.Put ("scene.pov.bak", "older") ;

  CHECK_CONTEXT ("moved") ;
  CHECK (MoveToBackup (file.c_str ()) == bkMoved) ;
  CHECK_EQ (folder.All (), std::string ("scene.pov.bak=new")) ;

  CHECK_CONTEXT ("half a text was written, and it comes back") ;
  folder.Put ("scene.pov", "hal") ;
  CHECK (MoveFromBackup (file.c_str ())) ;
  CHECK_EQ (folder.All (), std::string ("scene.pov=new")) ;

  CHECK_CONTEXT ("nothing was written") ;
  CHECK (MoveToBackup (file.c_str ()) == bkMoved) ;
  CHECK (MoveFromBackup (file.c_str ())) ;
  CHECK_EQ (folder.All (), std::string ("scene.pov=new")) ;
}

// The name in the editor can be a link to a file that is elsewhere: that file gets the text, and the link stays one. (Windows lets
// a user make links only in developer mode; otherwise there is nothing to test here.)

TEST_GROUP (SaveThroughLink)
{
  Folder        folder ;
  const std::string target = folder.Put ("target.pov", "one") ;
  const std::string link = folder.Name ("link.pov") ;

  if (!CreateSymbolicLink (link.c_str (), target.c_str (), SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE))
  {
    CHECK_EQ (GetLastError (), (DWORD) ERROR_PRIVILEGE_NOT_HELD) ;
    return ;
  }
  CHECK (MoveToBackup (link.c_str ()) == bkCopied) ;
  CHECK (Write (link, "two")) ;
  CHECK_EQ (folder.All (), std::string ("link.pov=two, link.pov.bak=one, target.pov=two")) ;
  CHECK ((GetFileAttributes (link.c_str ()) & FILE_ATTRIBUTE_REPARSE_POINT) != 0) ;

  CHECK_CONTEXT ("while it is read") ;
  Reader        reader (link, Engine) ;
  CHECK (Write (link, "three")) ;
  reader.Close () ;
  CHECK_EQ (folder.All (), std::string ("link.pov=three, link.pov.bak=one, target.pov=three")) ;
  CHECK ((GetFileAttributes (link.c_str ()) & FILE_ATTRIBUTE_REPARSE_POINT) != 0) ;
}

TEST_GROUP (SaveBackupInUse)
{
  static const struct
  {
    const char  *Name ;
    const char  *Who ;
    DWORD       Share ;
    TBackup     Result ;
    const char  *Files ;
  } cases [] =
  {
    { "scene.pov",     "POV-Ray itself",                              Engine,                             bkMoved,  "scene.pov.bak=new" },
    { "scene.pov",     "somebody who lets others write, as fopen",    FILE_SHARE_READ | FILE_SHARE_WRITE, bkCopied, "scene.pov=new, scene.pov.bak=new" },
    { "scene.pov",     "somebody who lets others read, nothing else", FILE_SHARE_READ,                    bkFailed, "scene.pov=new, scene.pov.bak=older" },
    { "scene.pov",     "somebody who wants it alone",                 0,                                  bkFailed, "scene.pov=new, scene.pov.bak=older" },
    // (it was scene.pov when the render began)
    { "scene.pov.bak", "POV-Ray itself",                              Engine,                             bkMoved,  "scene.pov.bak=new" },
    { "scene.pov.bak", "somebody who lets others read, nothing else", FILE_SHARE_READ,                    bkFailed, "scene.pov=new, scene.pov.bak=older" },
    { "scene.pov.bak", "somebody who wants it alone",                 0,                                  bkFailed, "scene.pov=new, scene.pov.bak=older" },
  } ;

  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    Folder      folder ;
    folder.Put ("scene.pov", "new") ;
    folder.Put ("scene.pov.bak", "older") ;
    const bool  bak = std::string (cases [i].Name) == "scene.pov.bak" ;
    Reader      reader (folder.Name (cases [i].Name), cases [i].Share) ;

    CHECK_CONTEXT ("%s is read by %s", cases [i].Name, cases [i].Who) ;
    CHECK (reader.Has ()) ;
    const TBackup result = MoveToBackup (folder.Name ("scene.pov").c_str ()) ;
    const DWORD error = GetLastError () ;
    CHECK_EQ ((int) result, (int) cases [i].Result) ;
    if (cases [i].Result == bkFailed)
      CHECK (error == ERROR_SHARING_VIOLATION || error == ERROR_ACCESS_DENIED) ;
    CHECK_EQ (reader.Read (), std::string (bak ? "older" : "new")) ;
    reader.Close () ;
    CHECK_EQ (folder.All (), std::string (cases [i].Files)) ;
  }
}
