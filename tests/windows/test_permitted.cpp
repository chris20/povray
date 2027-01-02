//******************************************************************************
///
/// @file tests/windows/test_permitted.cpp
///
/// Tests of the folders that scenes may write into or read from (windows/pvpermitted.h).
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

#include <stdlib.h>

#include <string>
#include <vector>

#include "pvpermitted.h"
#include "pvplaces.h"

#include "check.h"

// The folders that scenes may write into or read from (pvpermitted.h): how an entry is kept in pvengine.ini, and which folders the program
// may offer to permit when a scene wants to write there. The first two groups are about made-up folders; the last asks this Windows.

using namespace povwin ;

namespace
{

std::string Environment (const char *Name)
{
  const char            *value = getenv (Name) ;

  return (value != NULL ? value : "") ;
}

bool IsFolder (const std::string& Name)
{
  const DWORD           attributes = GetFileAttributes (Name.c_str ()) ;

  return (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) ;
}

bool Same (const std::string& One, const std::string& Other)
{
  return (InsideFolder (One, Other) && InsideFolder (Other, One)) ;
}

}

TEST_GROUP (PermittedEntries)
{
  static const struct { const char *Name ; const char *Text ; const char *Folder ; bool WithFolders ; } cases [] =
  {
    { "a name alone, as every version has written it",  "C:\\pics\\",                           "C:\\pics\\",                   true },
    { "with one of the program's own words",            "%PROFILEDIR%\\Insert Menu",            "%PROFILEDIR%\\Insert Menu",    true },
    { "the folder alone",                               "C:\\pics\\|this folder only",          "C:\\pics\\",                   false },
    { "typed by hand, with spaces",                     "C:\\my pics |  this folder only ",     "C:\\my pics",                  false },
    { "another text behind the mark: the stricter one", "C:\\pics\\|and its folders",           "C:\\pics\\",                   false },
    { "nothing behind it",                              "C:\\pics\\|",                          "C:\\pics\\",                   false },
    { "no folder",                                      "|this folder only",                    "",                             false },
    { "nothing",                                        "",                                     "",                             true },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    CHECK_CONTEXT ("%s", cases [i].Name) ;
    const PermittedFolder entry = PermittedFolderOf (cases [i].Text) ;
    CHECK_EQ (entry.Folder, std::string (cases [i].Folder)) ;
    CHECK_EQ (entry.WithFolders, cases [i].WithFolders) ;
    // and what the program writes for it is read as the same
    const PermittedFolder again = PermittedFolderOf (PermittedText (entry)) ;
    CHECK_EQ (again.Folder, entry.Folder) ;
    CHECK_EQ (again.WithFolders, entry.WithFolders) ;
  }
  CHECK_CONTEXT ("as it is written") ;
  CHECK_EQ (PermittedText (PermittedFolder ("C:\\pics\\")), std::string ("C:\\pics\\")) ;
  CHECK_EQ (PermittedText (PermittedFolder ("C:\\pics\\", false)), std::string ("C:\\pics\\|this folder only")) ;

  CHECK_CONTEXT ("a name that no folder can have, and that would be read as the folder of the user") ;
  CHECK_EQ (PermittedText (PermittedFolder ("C:\\Users\\me|\\pictures\\", false)), std::string ("")) ;
  CHECK_EQ (PermittedText (PermittedFolder ("C:\\Users\\me|\\pictures\\")), std::string ("")) ;
}

TEST_GROUP (PermittedOffers)
{
  const std::vector<std::string> alone = { "C:\\Users\\u", "D:\\POV-Ray\\" } ;
  const std::vector<std::string> closed = { "C:\\Windows", "C:\\Program Files\\", "C:\\Users\\u\\AppData\\Roaming", "C:\\Users\\u\\AppData\\Local" } ;
  static const struct { const char *Name ; const char *Folder ; bool Offered ; } cases [] =
  {
    { "a folder of the user",                           "C:\\Users\\u\\pics\\",                 true },
    { "the documents",                                  "C:\\Users\\u\\Documents\\",            true },
    { "the user's own folder",                          "C:\\Users\\u\\",                       false },
    { "written in another way",                         "c:/USERS/u",                           false },
    { "the folder of another user",                     "C:\\Users\\u2\\",                      true },
    { "where programs start by themselves",
      "C:\\Users\\u\\AppData\\Roaming\\Microsoft\\Windows\\Start Menu\\Programs\\Startup\\",    false },
    { "the settings of programs",                       "C:\\Users\\u\\AppData\\Local\\",       false },
    { "Windows",                                        "C:\\Windows\\Temp\\",                  false },
    { "a name that begins like it",                     "C:\\Windows pictures\\",               true },
    { "a program",                                      "c:\\program files\\Some Program\\",    false },
    { "a disk",                                         "D:\\",                                 true },
    { "this program, on another disk",                  "D:\\POV-Ray",                          false },
    { "a folder beside it",                             "D:\\POV-Ray\\renders\\",               true },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    CHECK_CONTEXT ("%s", cases [i].Name) ;
    CHECK_EQ (CanOfferFolder (cases [i].Folder, closed, alone), cases [i].Offered) ;
  }
  CHECK_CONTEXT ("nothing is known") ;
  CHECK (CanOfferFolder ("C:\\Users\\u\\", std::vector<std::string> (), std::vector<std::string> (1))) ;
}

TEST_GROUP (PermittedElsewhere)
{
  static const struct { const char *Folder ; bool Elsewhere ; } cases [] =
  {
    { "\\\\server\\pics\\",                                  true },
    { "//server/pics/",                                     true },
    { "\\\\localhost\\c$\\Users\\u\\AppData\\Roaming\\",     true },
    { "\\\\?\\C:\\Users\\u\\AppData\\Roaming\\",             true },
    { "\\\\.\\C:\\pics\\",                                 true },
    { "C:\\pics\\",                                        false },
    { "Z:\\",                                              false },
    { "\\pics\\",                                          false },
    { "\\",                                                false },
    { "",                                                   false },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    CHECK_CONTEXT ("%s", cases [i].Folder) ;
    CHECK_EQ (FolderIsElsewhere (cases [i].Folder), cases [i].Elsewhere) ;
  }
}

// under which name a folder is kept, and compared by the engine

TEST_GROUP (PermittedNames)
{
  static const char * const none [] = { "\\there is no such folder\\", "\\there is no such folder\\a\\", "|\\pictures\\", "\\a?b\\" } ;
  const std::string     user = Environment ("USERPROFILE") ;
  const std::string     programs = Environment ("ProgramFiles") + "\\" ;
  char                  text [MAX_PATH] = "" ;

  CHECK_CONTEXT ("a folder that is there") ;
  CHECK_EQ (FolderToPermit (programs), programs) ;
  CHECK_EQ (FolderAsCompared (programs), programs) ;
  CHECK_CONTEXT ("the short name of %s", programs.c_str ()) ;
  if (GetShortPathName (programs.c_str (), text, sizeof (text)) != 0 && strchr (text, '~') != NULL)
  {
    CHECK (Same (FolderToPermit (text), programs)) ;
    CHECK (Same (FolderAsCompared (text), programs)) ;
  }
  for (size_t i = 0 ; i < sizeof (none) / sizeof (none [0]) ; i++)
  {
    const std::string folder = user + none [i] ;
    CHECK_CONTEXT ("no folder: %s", folder.c_str ()) ;
    CHECK_EQ (FolderToPermit (folder), std::string ("")) ;
    CHECK_EQ (FolderAsCompared (folder), folder) ;
  }
  CHECK_CONTEXT ("a file") ;
  CHECK_EQ (FolderToPermit (Environment ("SystemRoot") + "\\explorer.exe\\"), std::string ("")) ;
  CHECK_CONTEXT ("another computer") ;
  CHECK_EQ (FolderAsCompared ("\\\\there-is-no-such-computer\\pics\\"), std::string ("\\\\there-is-no-such-computer\\pics\\")) ;
  CHECK_CONTEXT ("nothing") ;
  CHECK_EQ (FolderToPermit (""), std::string ("")) ;
  CHECK_EQ (FolderAsCompared (""), std::string ("")) ;
}

TEST_GROUP (PermittedOnThisWindows)
{
  const std::vector<std::string> closed = FoldersOfPrograms () ;
  const std::vector<std::string> alone (1, FolderOfUser ()) ;
  const std::string     user = Environment ("USERPROFILE") ;
  const std::string     roaming = Environment ("APPDATA") ;
  char                  text [MAX_PATH] = "" ;

  CHECK_CONTEXT ("the user's folder") ;
  CHECK (Same (alone [0], user)) ;
  CHECK (!CanOfferFolder (user, closed, alone)) ;
  CHECK (CanOfferFolder (user + "\\some pictures\\", closed, alone)) ;

  CHECK_CONTEXT ("the folders of programs") ;
  static const char * const names [] = { "SystemRoot", "ProgramFiles", "ProgramW6432", "ProgramFiles(x86)", "ProgramData", "APPDATA", "LOCALAPPDATA" } ;
  for (size_t i = 0 ; i < sizeof (names) / sizeof (names [0]) ; i++)
  {
    const std::string folder = Environment (names [i]) ;
    CHECK_CONTEXT ("%s: %s", names [i], folder.c_str ()) ;
    if (!folder.empty ())
      CHECK (!CanOfferFolder (folder + "\\a\\", closed, alone)) ;
  }

  // (it is called without knowing whether there is such a folder)
  CHECK_CONTEXT ("where a name leads to: no such folder") ;
  CHECK_EQ (FolderItLeadsTo (user + "\\there is no such folder\\a\\"), user + "\\there is no such folder\\a\\") ;
  CHECK_EQ (FolderItLeadsTo ("\\\\there-is-no-such-computer\\pics\\"), std::string ("\\\\there-is-no-such-computer\\pics\\")) ;
  CHECK_EQ (FolderItLeadsTo (""), std::string ("")) ;
  CHECK_CONTEXT ("where a name leads to: a folder") ;
  CHECK (Same (FolderItLeadsTo (Environment ("SystemRoot")), Environment ("SystemRoot"))) ;

  // Windows itself keeps a link to the settings of programs in the user's folder, for programs from the time of Windows XP
  const std::string link = user + "\\Application Data" ;
  CHECK_CONTEXT ("where a name leads to: %s", link.c_str ()) ;
  if (IsFolder (link) && !roaming.empty ())
  {
    CHECK (Same (FolderItLeadsTo (link), roaming)) ;
    CHECK (Same (FolderItLeadsTo (link + "\\Microsoft"), roaming + "\\Microsoft")) ;
  }

  const std::string programs = Environment ("ProgramFiles") ;
  CHECK_CONTEXT ("where a name leads to: the short name of %s", programs.c_str ()) ;
  if (GetShortPathName (programs.c_str (), text, sizeof (text)) != 0 && strchr (text, '~') != NULL)
    CHECK (Same (FolderItLeadsTo (text), programs)) ;
}
