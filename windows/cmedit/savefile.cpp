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

// Makes a file longer or shorter. Longer is possible only if the disk has the room for it.
static bool SetLength (HANDLE File, LONGLONG Length)
{
  LARGE_INTEGER end ;

  end.QuadPart = Length ;
  return (SetFilePointerEx (File, end, NULL, FILE_BEGIN) && SetEndOfFile (File)) ;
}

// Writes a text over what a file has from its beginning on. Tried is how far that has got, with the part that failed.
static bool WriteOver (HANDLE File, const char *Text, size_t Length, size_t &Tried)
{
  const LARGE_INTEGER   start = { 0 } ;
  DWORD                 wrote = 0 ;

  Tried = 0 ;
  if (!SetFilePointerEx (File, start, NULL, FILE_BEGIN))
    return (false) ;
  while (Tried < Length)
  {
    const char          *part = Text + Tried ;
    const DWORD         size = (DWORD) min (Length - Tried, (size_t) 1024 * 1024) ;

    Tried += size ;
    if (!WriteFile (File, part, size, &wrote, NULL))
      return (false) ;
    if (wrote != size)
    {
      SetLastError (ERROR_DISK_FULL) ;
      return (false) ;
    }
  }
  return (true) ;
}

// Reads what a file has that has just been opened, if that is not too much to be kept while another text is written
static bool ReadOld (HANDLE File, LONGLONG Length, std::string &Old)
{
  DWORD                 got = 0 ;

  if (Length > 64 * 1024 * 1024)
    return (false) ;
  try
  {
    Old.resize ((size_t) Length) ;
  }
  catch (const std::bad_alloc &)
  {
    return (false) ;
  }
  return (Old.empty () || (ReadFile (File, &Old [0], (DWORD) Old.size (), &got, NULL) && got == Old.size ())) ;
}

// The file is not cut off before the text is written: the room for all of it comes first. If it cannot be written nevertheless, since the
// room is not certain on a compressed drive for instance, the old text is put back.
static bool Write (LPCSTR FileName, DWORD Share, const char *Text, DWORD Length)
{
  HANDLE                h = CreateFile (FileName, GENERIC_READ | GENERIC_WRITE, Share, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL) ;
  const bool            made = GetLastError () != ERROR_ALREADY_EXISTS ;
  LARGE_INTEGER         before = { 0 } ;
  std::string           old ;
  size_t                tried = 0 ;

  if (h == INVALID_HANDLE_VALUE)
    return (false) ;
  const bool            known = GetFileSizeEx (h, &before) != 0 ;
  const bool            kept = known && ReadOld (h, before.QuadPart, old) ;
  if (known && (before.QuadPart >= Length || SetLength (h, Length)) && WriteOver (h, Text, Length, tried) && SetLength (h, Length))
    return (CloseHandle (h) != 0) ;

  const DWORD           error = GetLastError () ;
  if (kept)
    WriteOver (h, old.data (), min (tried, old.size ()), tried) ;
  if (known)
    SetLength (h, before.QuadPart) ;
  CloseHandle (h) ;
  if (made && !IsLink (FileName))
    DeleteFile (FileName) ;
  SetLastError (error) ;
  return (false) ;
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
