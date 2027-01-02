//******************************************************************************
///
/// @file windows/pvpermitted.cpp
///
/// The folders that scenes may write into or read from, as pvengine.ini has them (see pvpermitted.h).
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
#include <shlobj.h>

#include "pvfilename.h"
#include "pvpermitted.h"
#include "pvplaces.h"

namespace povwin
{

namespace
{

const char              ThisFolderOnly [] = "|this folder only" ;

// empty if this Windows has no such folder, or none that the program can name
std::string KnownFolder (const KNOWNFOLDERID& Id)
{
  std::string           name ;
  wchar_t               *path = NULL ;

  // (not verified: a folder that is on another computer would be asked for there)
  if (SUCCEEDED (SHGetKnownFolderPath (Id, KF_FLAG_DONT_VERIFY, NULL, &path)))
    name = NameToUse (path) ;
  CoTaskMemFree (path) ;
  return (name) ;
}

}

std::string PermittedText (const PermittedFolder& Entry)
{
  if (Entry.Folder.find (ThisFolderOnly [0]) != std::string::npos)
    return (std::string ()) ;
  return (Entry.WithFolders ? Entry.Folder : Entry.Folder + ThisFolderOnly) ;
}

PermittedFolder PermittedFolderOf (const std::string& Text)
{
  const size_t          mark = Text.find (ThisFolderOnly [0]) ;
  std::string           folder = Text.substr (0, mark) ;

  // whatever stands behind it: with less than was meant nothing is lost, with more something could be
  if (mark != std::string::npos)
    folder.erase (folder.find_last_not_of (" \t") + 1) ;
  return (PermittedFolder (folder, mark == std::string::npos)) ;
}

bool CanOfferFolder (const std::string& Folder, const std::vector<std::string>& Closed, const std::vector<std::string>& Alone)
{
  for (size_t i = 0 ; i < Closed.size () ; i++)
    if (InsideFolder (Folder, Closed [i]))
      return (false) ;
  for (size_t i = 0 ; i < Alone.size () ; i++)
    if (InsideFolder (Folder, Alone [i]) && InsideFolder (Alone [i], Folder))   // (each in the other: it is the same one)
      return (false) ;
  return (true) ;
}

std::string FolderToPermit (const std::string& Folder)
{
  const std::wstring    name = WideText (Folder.c_str ()) ;
  std::vector<wchar_t>  path (32768) ;
  const DWORD           attributes = GetFileAttributesW (name.c_str ()) ;

  if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
    return (std::string ()) ;
  const DWORD           length = GetLongPathNameW (name.c_str (), path.data (), (DWORD) path.size ()) ;
  return (length == 0 || length >= path.size () ? std::string () : NameToUse (path.data ())) ;
}

std::string FolderAsCompared (const std::string& Folder)
{
  char                  path [_MAX_PATH] ;

  // (a drive that is on another computer can keep the program waiting for half a minute if that one is switched off)
  if (Folder.size () < 3 || Folder [1] != ':' || GetDriveType (Folder.substr (0, 3).c_str ()) == DRIVE_REMOTE)
    return (Folder) ;
  const DWORD           length = GetLongPathName (Folder.c_str (), path, sizeof (path)) ;
  return (length == 0 || length >= sizeof (path) ? Folder : std::string (path)) ;
}

bool FolderIsElsewhere (const std::string& Folder)
{
  return (Folder.find_first_not_of ("\\/") >= 2 && Folder.size () > 2) ;
}

std::vector<std::string> FoldersOfPrograms (void)
{
  static const KNOWNFOLDERID *const ids [] =
  {
    &FOLDERID_Windows, &FOLDERID_ProgramFiles, &FOLDERID_ProgramFilesX86, &FOLDERID_ProgramData, &FOLDERID_RoamingAppData, &FOLDERID_LocalAppData,
    &FOLDERID_LocalAppDataLow, &FOLDERID_Startup, &FOLDERID_CommonStartup
  } ;
  const char            *programs = getenv ("ProgramW6432") ;   // (a 32-bit program is told only of its own folder)
  std::vector<std::string> folders ;

  for (size_t i = 0 ; i < sizeof (ids) / sizeof (ids [0]) ; i++)
  {
    const std::string   folder = KnownFolder (*ids [i]) ;
    if (!folder.empty ())
      folders.push_back (folder) ;
  }
  if (programs != NULL && *programs != '\0')
    folders.push_back (programs) ;
  return (folders) ;
}

std::string FolderOfUser (void)
{
  return (KnownFolder (FOLDERID_Profile)) ;
}

std::string FolderItLeadsTo (const std::string& Folder)
{
  static const wchar_t  prefix [] = L"\\\\?\\" ;
  static const size_t   length = sizeof (prefix) / sizeof (prefix [0]) - 1 ;
  std::vector<wchar_t>  path (32768) ;

  // (a look at another computer would tell it who the user is)
  if (Folder.size () < 3 || Folder [1] != ':')
    return (Folder) ;
  HANDLE folder = CreateFile (Folder.c_str (), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL) ;
  if (folder == INVALID_HANDLE_VALUE)
    return (Folder) ;
  const DWORD           size = GetFinalPathNameByHandleW (folder, path.data (), (DWORD) path.size (), FILE_NAME_NORMALIZED | VOLUME_NAME_DOS) ;
  CloseHandle (folder) ;
  if (size == 0 || size >= path.size () || wcsncmp (path.data (), prefix, length) != 0)
    return (Folder) ;
  // (what is on another computer has "UNC\" there, and is none of the folders that somebody asks about here)
  const std::string     result = NameToUse (path.data () + length) ;
  return (result.empty () ? Folder : result) ;
}

}
