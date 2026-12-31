//******************************************************************************
///
/// @file windows/cmedit/savefile.cpp
///
/// How a text gets into its file, also while somebody reads that file.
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
#include "cscintilla.h"
#include "editorinterface.h"
#include "savefile.h"
#include "settings.h"

static std::string BackupName (LPCSTR FileName)
{
  return (std::string (FileName) + ".bak") ;
}

// a symbolic link: writing goes to the file that it leads to, but a new name would be given to the link
static bool IsLink (LPCSTR FileName)
{
  WIN32_FIND_DATA       found ;
  HANDLE                h = FindFirstFile (FileName, &found) ;

  if (h == INVALID_HANDLE_VALUE)
    return (false) ;
  FindClose (h) ;
  return ((found.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 && found.dwReserved0 == IO_REPARSE_TAG_SYMLINK) ;
}

// Gives a file another name beside it, for as long as somebody reads it: Windows lets that be done if everybody who has it open lets
// others delete it. False: it has its name, and GetLastError has the reason.
static bool MoveAside (const std::string &FileName, std::string *Aside)
{
  const std::string     folder = FileName.substr (0, FileName.find_last_of ("\\/:") + 1) ;
  char                  name [MAX_PATH] ;

  if (GetTempFileName (folder.empty () ? "." : folder.c_str (), "pov", 0, name) == 0)
    return (false) ;
  if (MoveFileEx (FileName.c_str (), name, MOVEFILE_REPLACE_EXISTING))
  {
    *Aside = name ;
    return (true) ;
  }
  const DWORD error = GetLastError () ;
  DeleteFile (name) ;
  SetLastError (error) ;
  return (false) ;
}

TBackup MoveToBackup (LPCSTR FileName)
{
  const std::string     bak = BackupName (FileName) ;
  const DWORD           older = GetFileAttributes (bak.c_str ()) ;
  std::string           aside ;

  if (!FileExists (FileName))
    return (bkNoFile) ;
  if ((GetFileAttributes (FileName) & FILE_ATTRIBUTE_READONLY) != 0)
    return (bkReadOnly) ;
  if (older != INVALID_FILE_ATTRIBUTES && (older & (FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_DIRECTORY)) != 0)
  {
    SetLastError (ERROR_ACCESS_DENIED) ;
    return (bkFailed) ;
  }
  SettingsFileBackup (FileName) ;                   // a settings file: the day's backup, before it has another name
  if (!IsLink (FileName))
  {
    if (MoveFileEx (FileName, bak.c_str (), MOVEFILE_REPLACE_EXISTING))
      return (bkMoved) ;
    // the older backup can be what is in use: it was the scene when the render began
    if (older != INVALID_FILE_ATTRIBUTES && MoveAside (bak, &aside))
    {
      if (MoveFileEx (FileName, bak.c_str (), 0))
      {
        DeleteFile (aside.c_str ()) ;
        return (bkMoved) ;
      }
      MoveFileEx (aside.c_str (), bak.c_str (), 0) ;
    }
  }
  // The file stays. Nothing takes the place of the older backup before it is known that the text can be written into the file.
  HANDLE h = CreateFile (FileName, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL) ;
  if (h == INVALID_HANDLE_VALUE)
    return (bkFailed) ;
  CloseHandle (h) ;
  return (CopyFile (FileName, bak.c_str (), FALSE) ? bkCopied : bkFailed) ;
}

bool MoveFromBackup (LPCSTR FileName)
{
  return (MoveFileEx (BackupName (FileName).c_str (), FileName, MOVEFILE_REPLACE_EXISTING) != 0) ;
}

static bool Write (LPCSTR FileName, DWORD Share, const char *Text, DWORD Length)
{
  HANDLE      h = CreateFile (FileName, GENERIC_WRITE, Share, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL) ;
  DWORD       wrote = 0 ;

  if (h == INVALID_HANDLE_VALUE)
    return (false) ;
  const bool  ok = Length == 0 || (WriteFile (h, Text, Length, &wrote, NULL) && wrote == Length) ;
  const DWORD error = ok ? 0 : GetLastError () ;
  if (!CloseHandle (h))
    return (false) ;
  if (!ok)
    SetLastError (error) ;
  return (ok) ;
}

bool WriteTextFile (LPCSTR FileName, const char *Text, DWORD Length)
{
  std::string aside ;

  if (Write (FileName, 0, Text, Length))
    return (true) ;
  if (GetLastError () != ERROR_SHARING_VIOLATION)
    return (false) ;
  if (IsLink (FileName) || !MoveAside (FileName, &aside))
    return (Write (FileName, FILE_SHARE_READ, Text, Length)) ;      // who reads it lets others write to it, or this fails
  const bool  ok = Write (FileName, 0, Text, Length) ;
  if (ok)
    DeleteFile (aside.c_str ()) ;                   // (Windows does it when nobody reads it any more)
  else
  {
    const DWORD error = GetLastError () ;
    MoveFileEx (aside.c_str (), FileName, MOVEFILE_REPLACE_EXISTING) ;
    SetLastError (error) ;
  }
  return (ok) ;
}
