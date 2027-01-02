//******************************************************************************
///
/// @file tests/windows/test_places.cpp
///
/// Tests of the choice of home, documents and settings folder in
/// windows/pvplaces.h: ChoosePlaces, given made-up facts of the machine.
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

#include <cctype>
#include <set>
#include <string>
#include <vector>

#include "pvplaces.h"

#include "check.h"

using namespace povwin ;

// Every expected value below is worked out by hand from the rules in pvplaces.h's comments. The machine is made up: a
// fake disk is two sets of names, folders and files, compared without regard to case and to a final backslash (a file
// also makes the folders it is in). The fake does not take a forward slash for a backslash, so that a check with
// forward slashes in the facts shows that ChoosePlaces asks about the names it returns. Unless a case says otherwise
// the program is in X:\pov\bin\, the user's folder is C:\Users\u, the shell's Documents folder C:\Users\u\Documents,
// there are no registry entries and no older versions, and the start is an ordinary one. A beta is "3.8-beta" of
// generation "3.8"; the final "3.8" of the same generation.

namespace
{

// ---------------------------------------------------------------------------------------------------------------
// The fake disk and the facts that look at it.

std::string Key (const std::string &name)
{
  std::string key ;
  for (size_t i = 0 ; i < name.size () ; i++)
    key += (char) tolower ((unsigned char) name [i]) ;
  while (!key.empty () && key [key.size () - 1] == '\\')
    key.erase (key.size () - 1) ;
  return (key) ;
}

struct FakeDisk
{
  std::set<std::string> Dirs ;
  std::set<std::string> Files ;

  void AddDir (const std::string &name)
  {
    std::string key = Key (name) ;
    while (!key.empty ())
    {
      Dirs.insert (key) ;
      size_t s = key.find_last_of ('\\') ;
      if (s == std::string::npos)
        break ;
      key.erase (s) ;
    }
  }

  // a file, and the folders it is in
  void AddFile (const std::string &name)
  {
    std::string key = Key (name) ;
    Files.insert (key) ;
    size_t s = key.find_last_of ('\\') ;
    if (s != std::string::npos)
      AddDir (key.substr (0, s)) ;
  }

  bool HasDir (const std::string &name) const
  {
    return (Dirs.count (Key (name)) != 0) ;
  }

  bool HasFile (const std::string &name) const
  {
    return (Files.count (Key (name)) != 0) ;
  }
} ;

// the usual facts, looking at the disk given
PlaceFacts Facts (const FakeDisk &disk)
{
  const FakeDisk *d = &disk ;
  PlaceFacts f ;

  f.programDir = "X:\\pov\\bin\\" ;
  f.userDir = "C:\\Users\\u" ;
  f.shellDocumentsDir = "C:\\Users\\u\\Documents" ;
  f.unattended = false ;
  f.dirExists = [d] (const std::string &name) { return (d->HasDir (name)) ; } ;
  f.fileExists = [d] (const std::string &name) { return (d->HasFile (name)) ; } ;
  return (f) ;
}

OlderVersion Older (const char *name, const char *home, const char *docPath, bool sameGeneration)
{
  OlderVersion o ;
  o.name = name ;
  o.home = home ;
  o.docPath = docPath ;
  o.sameGeneration = sameGeneration ;
  return (o) ;
}

Places Beta (const PlaceFacts &f)
{
  return (ChoosePlaces (f, "3.8-beta", "3.8", true)) ;
}

Places Final (const PlaceFacts &f)
{
  return (ChoosePlaces (f, "3.8", "3.8", false)) ;
}

// ---------------------------------------------------------------------------------------------------------------
// Text forms of results, so that one check covers a whole part of a result and a failure shows it whole.

std::string HomeText (const Places &p)
{
  const char *from = p.homeFrom == kHomeProgramParent ? "program's parent" :
                     p.homeFrom == kHomeRegistry ? "registry" :
                     p.homeFrom == kHomeProgramDir ? "program's folder" : "?" ;
  return (p.home + " (" + from + ")") ;
}

std::string DocsText (const Places &p)
{
  const char *from = p.documentsFrom == kDocsRegistry ? "registry" :
                     p.documentsFrom == kDocsDefault ? "default" :
                     p.documentsFrom == kDocsNone ? "none" : "?" ;
  return (p.documents + " (" + from + ")") ;
}

std::string SettingsText (const Places &p)
{
  const char *from = p.settingsFrom == kSettingsGiven ? "given" :
                     p.settingsFrom == kSettingsUser ? "user" :
                     p.settingsFrom == kSettingsDocuments ? "documents" : "?" ;
  return (p.settings + " (" + from + ")") ;
}

std::string FlagsText (const Places &p)
{
  return (std::string ("folder ") + (p.settingsDirExists ? "yes" : "no") +
          ", file " + (p.settingsFileExists ? "yes" : "no") +
          ", create " + (p.mayCreate ? "yes" : "no") +
          ", ask " + (p.askTakeOver ? "yes" : "no")) ;
}

// "name dir same" or "name dir older" for each source, joined by " ; "; "none" when there are none
std::string SourcesText (const Places &p)
{
  if (p.sources.empty ())
    return ("none") ;
  std::string text ;
  for (size_t i = 0 ; i < p.sources.size () ; i++)
  {
    if (i > 0)
      text += " ; " ;
    text += p.sources [i].name + " " + p.sources [i].dir + (p.sources [i].sameGeneration ? " same" : " older") ;
  }
  return (text) ;
}

std::string AllText (const Places &p)
{
  return (HomeText (p) + " | " + DocsText (p) + " | " + SettingsText (p) + " | " + FlagsText (p) + " | " + SourcesText (p)) ;
}

// whether a folder ends in exactly one backslash
bool EndsInOneBackslash (const std::string &folder)
{
  size_t n = folder.size () ;
  return (n >= 1 && folder [n - 1] == '\\' && (n < 2 || folder [n - 2] != '\\') && folder.find ('/') == std::string::npos) ;
}

} // namespace

// ---------------------------------------------------------------------------------------------------------------
// Home: the program's parent if it has a folder help, sounds or tiles; else, without /INIDIR, the registry's Home if
// it has one of them; else the program's folder.

TEST_GROUP (PlacesHome)
{
  {
    FakeDisk disk ;
    disk.AddDir ("X:\\pov\\help") ;
    CHECK_CONTEXT ("help beside the program's folder") ;
    CHECK_EQ (HomeText (Beta (Facts (disk))), std::string ("X:\\pov\\ (program's parent)")) ;
  }
  {
    FakeDisk disk ;
    disk.AddDir ("X:\\pov\\help") ;
    disk.AddDir ("D:\\pov37\\help") ;
    PlaceFacts f = Facts (disk) ;
    f.registryHome = "D:\\pov37\\" ;
    CHECK_CONTEXT ("the program's parent wins over a valid registry Home") ;
    CHECK_EQ (HomeText (Beta (f)), std::string ("X:\\pov\\ (program's parent)")) ;
  }
  {
    FakeDisk disk ;
    disk.AddDir ("X:\\pov\\sounds") ;
    CHECK_CONTEXT ("only sounds beside the program's folder") ;
    CHECK_EQ (HomeText (Beta (Facts (disk))), std::string ("X:\\pov\\ (program's parent)")) ;
  }
  {
    FakeDisk disk ;
    disk.AddDir ("X:\\pov\\tiles") ;
    CHECK_CONTEXT ("only tiles beside the program's folder") ;
    CHECK_EQ (HomeText (Beta (Facts (disk))), std::string ("X:\\pov\\ (program's parent)")) ;
  }
  {
    FakeDisk disk ;
    disk.AddDir ("X:\\pov\\include") ;
    disk.AddFile ("X:\\pov\\help") ;
    CHECK_CONTEXT ("no standard folders beside the program (a file named help is not one), no registry") ;
    CHECK_EQ (HomeText (Beta (Facts (disk))), std::string ("X:\\pov\\bin\\ (program's folder)")) ;
  }
  {
    FakeDisk disk ;
    disk.AddDir ("D:\\pov37\\help") ;
    PlaceFacts f = Facts (disk) ;
    f.registryHome = "D:\\pov37\\" ;
    CHECK_CONTEXT ("no standard folders beside the program, a registry Home with help") ;
    CHECK_EQ (HomeText (Beta (f)), std::string ("D:\\pov37\\ (registry)")) ;
  }
  {
    FakeDisk disk ;
    disk.AddDir ("D:\\pov37\\tiles") ;
    PlaceFacts f = Facts (disk) ;
    f.registryHome = "D:\\pov37" ;
    CHECK_CONTEXT ("a registry Home with only tiles, written without a final backslash") ;
    CHECK_EQ (HomeText (Beta (f)), std::string ("D:\\pov37\\ (registry)")) ;
  }
  {
    FakeDisk disk ;
    disk.AddDir ("D:\\Misc\\scenes") ;
    PlaceFacts f = Facts (disk) ;
    f.registryHome = "D:\\Misc\\" ;
    CHECK_CONTEXT ("a registry Home without the standard folders (this laptop's D:\\Misc\\) is passed over") ;
    CHECK_EQ (HomeText (Beta (f)), std::string ("X:\\pov\\bin\\ (program's folder)")) ;
  }
  {
    FakeDisk disk ;
    PlaceFacts f = Facts (disk) ;
    f.registryHome = "D:\\gone\\" ;
    CHECK_CONTEXT ("a registry Home that does not exist") ;
    CHECK_EQ (HomeText (Beta (f)), std::string ("X:\\pov\\bin\\ (program's folder)")) ;
  }
  {
    FakeDisk disk ;
    disk.AddDir ("D:\\pov37\\help") ;
    PlaceFacts f = Facts (disk) ;
    f.registryHome = "D:\\pov37\\" ;
    f.givenSettingsDir = "K:\\ini\\" ;
    CHECK_CONTEXT ("/INIDIR given: a valid registry Home is not used") ;
    CHECK_EQ (HomeText (Beta (f)), std::string ("X:\\pov\\bin\\ (program's folder)")) ;
  }
  {
    FakeDisk disk ;
    disk.AddDir ("X:\\pov\\help") ;
    PlaceFacts f = Facts (disk) ;
    f.givenSettingsDir = "K:\\ini\\" ;
    CHECK_CONTEXT ("/INIDIR given: the program's parent still counts") ;
    CHECK_EQ (HomeText (Beta (f)), std::string ("X:\\pov\\ (program's parent)")) ;
  }
  {
    FakeDisk disk ;
    disk.AddDir ("X:\\help") ;
    PlaceFacts f = Facts (disk) ;
    f.programDir = "X:\\" ;
    CHECK_CONTEXT ("the program in a drive's root: it has no parent") ;
    CHECK_EQ (HomeText (Beta (f)), std::string ("X:\\ (program's folder)")) ;
  }
  {
    FakeDisk disk ;
    disk.AddDir ("X:\\pov\\help") ;
    CHECK_CONTEXT ("home is the same for the final") ;
    CHECK_EQ (HomeText (Final (Facts (disk))), std::string ("X:\\pov\\ (program's parent)")) ;
  }
}

// ---------------------------------------------------------------------------------------------------------------
// Documents: without /INIDIR the registry's DocPath if that folder exists; else Documents\POV-Ray\v<dirVersion>\
// under the shell's Documents folder, whether it exists or not; else home.

TEST_GROUP (PlacesDocuments)
{
  {
    FakeDisk disk ;
    disk.AddDir ("D:\\My Scenes\\POV") ;
    PlaceFacts f = Facts (disk) ;
    f.registryDocPath = "D:\\My Scenes\\POV" ;
    CHECK_CONTEXT ("an existing registry DocPath") ;
    CHECK_EQ (DocsText (Beta (f)), std::string ("D:\\My Scenes\\POV\\ (registry)")) ;
  }
  {
    FakeDisk disk ;
    disk.AddDir ("D:\\My Scenes\\POV") ;
    PlaceFacts f = Facts (disk) ;
    f.registryDocPath = "D:\\My Scenes\\POV" ;
    f.shellDocumentsDir = "" ;
    CHECK_CONTEXT ("an existing registry DocPath, no shell Documents folder") ;
    CHECK_EQ (DocsText (Beta (f)), std::string ("D:\\My Scenes\\POV\\ (registry)")) ;
  }
  {
    FakeDisk disk ;
    PlaceFacts f = Facts (disk) ;
    f.registryDocPath = "D:\\My Scenes\\POV\\" ;
    CHECK_CONTEXT ("a registry DocPath that does not exist") ;
    CHECK_EQ (DocsText (Beta (f)), std::string ("C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ (default)")) ;
  }
  {
    FakeDisk disk ;
    disk.AddDir ("D:\\My Scenes\\POV") ;
    PlaceFacts f = Facts (disk) ;
    f.registryDocPath = "D:\\My Scenes\\POV" ;
    f.givenSettingsDir = "K:\\ini" ;
    CHECK_CONTEXT ("/INIDIR given: an existing registry DocPath is not used") ;
    CHECK_EQ (DocsText (Beta (f)), std::string ("C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ (default)")) ;
  }
  {
    FakeDisk disk ;
    CHECK_CONTEXT ("no registry DocPath: the default, which need not exist") ;
    CHECK_EQ (DocsText (Beta (Facts (disk))), std::string ("C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ (default)")) ;
  }
  {
    FakeDisk disk ;
    disk.AddDir ("C:\\Users\\u\\Documents\\POV-Ray\\v3.8") ;
    CHECK_CONTEXT ("the default of the final") ;
    CHECK_EQ (DocsText (Final (Facts (disk))), std::string ("C:\\Users\\u\\Documents\\POV-Ray\\v3.8\\ (default)")) ;
  }
  {
    FakeDisk disk ;
    disk.AddDir ("X:\\pov\\help") ;
    PlaceFacts f = Facts (disk) ;
    f.shellDocumentsDir = "" ;
    CHECK_CONTEXT ("neither a registry DocPath nor a shell Documents folder: home") ;
    CHECK_EQ (DocsText (Beta (f)), std::string ("X:\\pov\\ (none)")) ;
  }
  {
    FakeDisk disk ;
    PlaceFacts f = Facts (disk) ;
    f.registryDocPath = "D:\\gone" ;
    f.shellDocumentsDir = "" ;
    CHECK_CONTEXT ("a registry DocPath that does not exist and no shell Documents folder: home, the program's folder") ;
    CHECK_EQ (DocsText (Beta (f)), std::string ("X:\\pov\\bin\\ (none)")) ;
  }
  {
    FakeDisk disk ;
    disk.AddDir ("X:\\pov\\help") ;
    disk.AddDir ("D:\\My Scenes\\POV") ;
    PlaceFacts f = Facts (disk) ;
    f.registryDocPath = "D:\\My Scenes\\POV" ;
    f.shellDocumentsDir = "" ;
    f.givenSettingsDir = "K:\\ini" ;
    CHECK_CONTEXT ("/INIDIR given, no shell Documents folder: home, not the registry's") ;
    CHECK_EQ (DocsText (Beta (f)), std::string ("X:\\pov\\ (none)")) ;
  }
}

// ---------------------------------------------------------------------------------------------------------------
// Settings: the /INIDIR folder; else .povray\<dirVersion>\ in the user's folder; else documents\ini\. Whether the
// folder is there and holds a pvengine.ini.

TEST_GROUP (PlacesSettings)
{
  {
    FakeDisk disk ;
    disk.AddDir ("D:\\My Scenes\\POV") ;
    disk.AddDir ("D:\\pov37\\help") ;
    disk.AddFile ("C:\\Users\\u\\.povray\\3.8-beta\\pvengine.ini") ;
    PlaceFacts f = Facts (disk) ;
    f.givenSettingsDir = "K:\\ini" ;
    f.registryHome = "D:\\pov37" ;
    f.registryDocPath = "D:\\My Scenes\\POV" ;
    CHECK_CONTEXT ("/INIDIR wins over the per-user folder and the registry") ;
    CHECK_EQ (SettingsText (Beta (f)), std::string ("K:\\ini\\ (given)")) ;
    f.userDir = "" ;
    f.shellDocumentsDir = "" ;
    CHECK_CONTEXT ("/INIDIR with no user folder and no Documents folder") ;
    CHECK_EQ (SettingsText (Beta (f)), std::string ("K:\\ini\\ (given)")) ;
  }
  {
    FakeDisk disk ;
    CHECK_CONTEXT ("a beta's per-user folder") ;
    CHECK_EQ (SettingsText (Beta (Facts (disk))), std::string ("C:\\Users\\u\\.povray\\3.8-beta\\ (user)")) ;
    CHECK_CONTEXT ("the final's per-user folder") ;
    CHECK_EQ (SettingsText (Final (Facts (disk))), std::string ("C:\\Users\\u\\.povray\\3.8\\ (user)")) ;
  }
  {
    FakeDisk disk ;
    disk.AddDir ("D:\\My Scenes\\POV") ;
    PlaceFacts f = Facts (disk) ;
    f.registryDocPath = "D:\\My Scenes\\POV" ;
    CHECK_CONTEXT ("the per-user folder wins over the registry's DocPath") ;
    CHECK_EQ (SettingsText (Beta (f)), std::string ("C:\\Users\\u\\.povray\\3.8-beta\\ (user)")) ;
  }
  {
    FakeDisk disk ;
    PlaceFacts f = Facts (disk) ;
    f.userDir = "" ;
    CHECK_CONTEXT ("no user folder: documents\\ini\\") ;
    CHECK_EQ (SettingsText (Beta (f)), std::string ("C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ini\\ (documents)")) ;
  }
  {
    FakeDisk disk ;
    disk.AddDir ("D:\\My Scenes\\POV") ;
    PlaceFacts f = Facts (disk) ;
    f.userDir = "" ;
    f.registryDocPath = "D:\\My Scenes\\POV" ;
    CHECK_CONTEXT ("no user folder, an existing registry DocPath: its ini\\") ;
    CHECK_EQ (SettingsText (Beta (f)), std::string ("D:\\My Scenes\\POV\\ini\\ (documents)")) ;
  }
  {
    FakeDisk disk ;
    PlaceFacts f = Facts (disk) ;
    f.userDir = "" ;
    f.shellDocumentsDir = "" ;
    CHECK_CONTEXT ("no user folder and no Documents folder: home\\ini\\") ;
    CHECK_EQ (SettingsText (Beta (f)), std::string ("X:\\pov\\bin\\ini\\ (documents)")) ;
  }

  // whether the folder is there and holds a pvengine.ini
  {
    FakeDisk disk ;
    CHECK_CONTEXT ("per-user folder missing") ;
    CHECK_EQ (FlagsText (Beta (Facts (disk))), std::string ("folder no, file no, create yes, ask no")) ;
  }
  {
    FakeDisk disk ;
    disk.AddDir ("C:\\Users\\u\\.povray\\3.8-beta") ;
    CHECK_CONTEXT ("per-user folder there, empty") ;
    CHECK_EQ (FlagsText (Beta (Facts (disk))), std::string ("folder yes, file no, create yes, ask no")) ;
  }
  {
    FakeDisk disk ;
    disk.AddFile ("C:\\Users\\u\\.povray\\3.8-beta\\pvengine.ini") ;
    CHECK_CONTEXT ("per-user folder with its pvengine.ini") ;
    CHECK_EQ (FlagsText (Beta (Facts (disk))), std::string ("folder yes, file yes, create yes, ask no")) ;
    CHECK_CONTEXT ("the beta's file is not the final's") ;
    CHECK_EQ (FlagsText (Final (Facts (disk))), std::string ("folder no, file no, create yes, ask yes")) ;
  }
  {
    FakeDisk disk ;
    disk.AddFile ("C:\\Users\\u\\.povray\\3.8-beta\\povray.ini") ;
    CHECK_CONTEXT ("per-user folder with another file only") ;
    CHECK_EQ (FlagsText (Beta (Facts (disk))), std::string ("folder yes, file no, create yes, ask no")) ;
  }
  {
    FakeDisk disk ;
    disk.AddFile ("K:\\ini\\pvengine.ini") ;
    PlaceFacts f = Facts (disk) ;
    f.givenSettingsDir = "K:\\ini" ;
    CHECK_CONTEXT ("/INIDIR folder with its pvengine.ini") ;
    CHECK_EQ (FlagsText (Beta (f)), std::string ("folder yes, file yes, create yes, ask no")) ;
    f.givenSettingsDir = "K:\\other" ;
    CHECK_CONTEXT ("/INIDIR folder that does not exist") ;
    CHECK_EQ (FlagsText (Beta (f)), std::string ("folder no, file no, create yes, ask no")) ;
  }
}

// ---------------------------------------------------------------------------------------------------------------
// Separators: facts with and without a final separator, with two, and with forward slashes give the same result, each
// folder ending in one backslash.

namespace
{

struct SeparatorForm
{
  const char  *What ;
  const char  *ProgramDir ;
  const char  *RegistryHome ;
  const char  *RegistryDocPath ;
  const char  *UserDir ;
  const char  *ShellDocuments ;
  const char  *OlderHome ;
  const char  *OlderDocPath ;
  const char  *Given ;
} ;

const SeparatorForm SeparatorForms [] =
{
  { "with a final backslash",
    "X:\\pov\\bin\\", "D:\\pov37\\", "D:\\My Scenes\\POV\\", "C:\\Users\\u\\", "C:\\Users\\u\\Documents\\",
    "D:\\pov37\\", "D:\\Docs37\\", "K:\\ini\\" },
  { "without",
    "X:\\pov\\bin", "D:\\pov37", "D:\\My Scenes\\POV", "C:\\Users\\u", "C:\\Users\\u\\Documents",
    "D:\\pov37", "D:\\Docs37", "K:\\ini" },
  { "with two",
    "X:\\pov\\bin\\\\", "D:\\pov37\\\\", "D:\\My Scenes\\POV\\\\", "C:\\Users\\u\\\\", "C:\\Users\\u\\Documents\\\\",
    "D:\\pov37\\\\", "D:\\Docs37\\\\", "K:\\ini\\\\" },
  { "with forward slashes and a final one",
    "X:/pov/bin/", "D:/pov37/", "D:/My Scenes/POV/", "C:/Users/u/", "C:/Users/u/Documents/",
    "D:/pov37/", "D:/Docs37/", "K:/ini/" },
  { "with forward slashes, none final",
    "X:/pov/bin", "D:/pov37", "D:/My Scenes/POV", "C:/Users/u", "C:/Users/u/Documents",
    "D:/pov37", "D:/Docs37", "K:/ini" },
  { "mixed",
    "X:\\pov/bin/", "D:/pov37\\", "D:\\My Scenes/POV", "C:/Users\\u", "C:\\Users/u/Documents\\",
    "D:\\pov37/", "D:/Docs37", "K:\\ini/" },
} ;

PlaceFacts SeparatorFacts (const FakeDisk &disk, const SeparatorForm &form, bool given)
{
  PlaceFacts f = Facts (disk) ;
  f.programDir = form.ProgramDir ;
  f.registryHome = form.RegistryHome ;
  f.registryDocPath = form.RegistryDocPath ;
  f.userDir = form.UserDir ;
  f.shellDocumentsDir = form.ShellDocuments ;
  f.older.push_back (Older ("v3.7", form.OlderHome, form.OlderDocPath, false)) ;
  f.older.push_back (Older ("v3.6", form.OlderHome, "", false)) ;
  if (given)
    f.givenSettingsDir = form.Given ;
  return (f) ;
}

bool AllEndInOneBackslash (const Places &p)
{
  bool ok = EndsInOneBackslash (p.home) && EndsInOneBackslash (p.documents) && EndsInOneBackslash (p.settings) ;
  for (size_t i = 0 ; i < p.sources.size () ; i++)
    ok = ok && EndsInOneBackslash (p.sources [i].dir) ;
  return (ok) ;
}

} // namespace

TEST_GROUP (PlacesSeparators)
{
  // the registry's home and DocPath both valid; settings of the final's beta, of 3.7 (under its DocPath) and of 3.6
  // (under its home, since its Documents folder has none)
  FakeDisk disk ;
  disk.AddDir ("D:\\pov37\\help") ;
  disk.AddDir ("D:\\My Scenes\\POV") ;
  disk.AddFile ("C:\\Users\\u\\.povray\\3.8-beta\\pvengine.ini") ;
  disk.AddFile ("D:\\Docs37\\ini\\pvengine.ini") ;
  disk.AddFile ("D:\\pov37\\ini\\pvengine.ini") ;

  const std::string expected =
    "D:\\pov37\\ (registry) | D:\\My Scenes\\POV\\ (registry) | C:\\Users\\u\\.povray\\3.8\\ (user) | "
    "folder no, file no, create yes, ask yes | "
    "3.8-beta C:\\Users\\u\\.povray\\3.8-beta\\ same ; v3.7 D:\\Docs37\\ini\\ older ; v3.6 D:\\pov37\\ini\\ older" ;
  const std::string expectedGiven =
    "X:\\pov\\bin\\ (program's folder) | C:\\Users\\u\\Documents\\POV-Ray\\v3.8\\ (default) | K:\\ini\\ (given) | "
    "folder no, file no, create yes, ask no | none" ;

  for (size_t i = 0 ; i < sizeof (SeparatorForms) / sizeof (SeparatorForms [0]) ; i++)
  {
    const SeparatorForm &form = SeparatorForms [i] ;
    Places p = Final (SeparatorFacts (disk, form, false)) ;
    CHECK_CONTEXT ("separators %s, without /INIDIR", form.What) ;
    CHECK_EQ (AllText (p), expected) ;
    CHECK (AllEndInOneBackslash (p)) ;
    p = Final (SeparatorFacts (disk, form, true)) ;
    CHECK_CONTEXT ("separators %s, with /INIDIR", form.What) ;
    CHECK_EQ (AllText (p), expectedGiven) ;
    CHECK (AllEndInOneBackslash (p)) ;
  }

  // a fact that is only a drive's root keeps its one backslash
  {
    FakeDisk none ;
    PlaceFacts f = Facts (none) ;
    f.programDir = "X:/" ;
    f.givenSettingsDir = "K:" ;
    Places p = Beta (f) ;
    CHECK_CONTEXT ("a drive's root as the program's folder and as /INIDIR") ;
    CHECK_EQ (HomeText (p), std::string ("X:\\ (program's folder)")) ;
    CHECK_EQ (SettingsText (p), std::string ("K:\\ (given)")) ;
  }
}

// ---------------------------------------------------------------------------------------------------------------
// An unattended start (/EXIT, /DEMO, /BENCHMARK): nothing may be made and no question asked, but the folders are named
// as in an ordinary start.

TEST_GROUP (PlacesUnattended)
{
  FakeDisk disk ;
  disk.AddFile ("C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ini\\pvengine.ini") ;
  PlaceFacts f = Facts (disk) ;
  f.older.push_back (Older ("v3.8-beta", "", "", true)) ;

  CHECK_CONTEXT ("the same start, attended: the question is due") ;
  CHECK_EQ (FlagsText (Beta (f)), std::string ("folder no, file no, create yes, ask yes")) ;

  f.unattended = true ;
  Places p = Beta (f) ;
  CHECK_CONTEXT ("unattended: nothing made, nothing asked, no sources") ;
  CHECK_EQ (FlagsText (p), std::string ("folder no, file no, create no, ask no")) ;
  CHECK_EQ (SourcesText (p), std::string ("none")) ;
  CHECK_CONTEXT ("unattended: the settings folder is still named") ;
  CHECK_EQ (SettingsText (p), std::string ("C:\\Users\\u\\.povray\\3.8-beta\\ (user)")) ;
  CHECK_EQ (DocsText (p), std::string ("C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ (default)")) ;

  disk.AddFile ("C:\\Users\\u\\.povray\\3.8-beta\\pvengine.ini") ;
  CHECK_CONTEXT ("unattended, the per-user folder there") ;
  CHECK_EQ (FlagsText (Beta (f)), std::string ("folder yes, file yes, create no, ask no")) ;

  f.givenSettingsDir = "K:\\ini" ;
  CHECK_CONTEXT ("unattended with /INIDIR") ;
  CHECK_EQ (FlagsText (Beta (f)), std::string ("folder no, file no, create no, ask no")) ;
  CHECK_EQ (SettingsText (Beta (f)), std::string ("K:\\ini\\ (given)")) ;
}

// ---------------------------------------------------------------------------------------------------------------
// The question: due only without /INIDIR, with the per-user folder, attended, when that folder does not exist and
// older settings are found. The sources, nearest first: the other per-user folder of this generation, then each older
// version as listed (the first of <docPath>\ini\, Documents\POV-Ray\<name>\ini\ and <home>\ini\ that holds a
// pvengine.ini).

TEST_GROUP (PlacesQuestion)
{
  // a beta with no .povray\3.8-beta and the 3.8 beta's settings under Documents, through its own registry key
  {
    FakeDisk disk ;
    disk.AddFile ("C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ini\\pvengine.ini") ;
    PlaceFacts f = Facts (disk) ;
    f.older.push_back (Older ("v3.8-beta", "", "", true)) ;
    Places p = Beta (f) ;
    CHECK_CONTEXT ("beta, settings under Documents through a key with no DocPath") ;
    CHECK_EQ (FlagsText (p), std::string ("folder no, file no, create yes, ask yes")) ;
    CHECK_EQ (SourcesText (p), std::string ("v3.8-beta C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ini\\ same")) ;

    f.older [0].docPath = "C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta" ;
    CHECK_CONTEXT ("beta, settings under Documents through a key with its DocPath") ;
    CHECK_EQ (SourcesText (Beta (f)), std::string ("v3.8-beta C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ini\\ same")) ;

    disk.AddDir ("C:\\Users\\u\\.povray\\3.8-beta") ;
    p = Beta (f) ;
    CHECK_CONTEXT ("not due when the per-user folder exists, even empty") ;
    CHECK_EQ (FlagsText (p), std::string ("folder yes, file no, create yes, ask no")) ;
    CHECK_EQ (SourcesText (p), std::string ("none")) ;
  }
  {
    FakeDisk disk ;
    disk.AddFile ("C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ini\\pvengine.ini") ;
    PlaceFacts f = Facts (disk) ;
    f.older.push_back (Older ("v3.8-beta", "", "", true)) ;
    f.givenSettingsDir = "K:\\ini" ;
    Places p = Beta (f) ;
    CHECK_CONTEXT ("not due with /INIDIR") ;
    CHECK_EQ (FlagsText (p), std::string ("folder no, file no, create yes, ask no")) ;
    CHECK_EQ (SourcesText (p), std::string ("none")) ;
  }
  {
    FakeDisk disk ;
    disk.AddFile ("C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ini\\pvengine.ini") ;
    PlaceFacts f = Facts (disk) ;
    f.older.push_back (Older ("v3.8-beta", "", "", true)) ;
    f.userDir = "" ;
    Places p = Beta (f) ;
    CHECK_CONTEXT ("not due without a per-user folder (the settings are under Documents)") ;
    CHECK_EQ (FlagsText (p), std::string ("folder yes, file yes, create yes, ask no")) ;
    CHECK_EQ (SourcesText (p), std::string ("none")) ;
  }
  {
    FakeDisk disk ;
    disk.AddDir ("C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ini") ;
    disk.AddFile ("D:\\Docs37\\ini\\povray.ini") ;
    disk.AddDir ("C:\\Users\\u\\.povray\\3.8") ;
    PlaceFacts f = Facts (disk) ;
    f.older.push_back (Older ("v3.8-beta", "", "", true)) ;
    f.older.push_back (Older ("v3.7", "D:\\pov37", "D:\\Docs37", false)) ;
    Places p = Beta (f) ;
    CHECK_CONTEXT ("not due when nothing is found (folders without a pvengine.ini)") ;
    CHECK_EQ (FlagsText (p), std::string ("folder no, file no, create yes, ask no")) ;
    CHECK_EQ (SourcesText (p), std::string ("none")) ;
    f.older.clear () ;
    CHECK_CONTEXT ("not due with no older versions and no other per-user folder") ;
    CHECK_EQ (SourcesText (Beta (f)), std::string ("none")) ;
  }

  // the final finds .povray\3.8-beta first and lists it before the registry's entries
  {
    FakeDisk disk ;
    disk.AddFile ("C:\\Users\\u\\.povray\\3.8-beta\\pvengine.ini") ;
    disk.AddFile ("C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ini\\pvengine.ini") ;
    disk.AddFile ("C:\\Users\\u\\Documents\\POV-Ray\\v3.7\\ini\\pvengine.ini") ;
    PlaceFacts f = Facts (disk) ;
    f.older.push_back (Older ("v3.8", "", "", true)) ;
    f.older.push_back (Older ("v3.8-beta", "", "", true)) ;
    f.older.push_back (Older ("v3.7", "", "", false)) ;
    Places p = Final (f) ;
    CHECK_CONTEXT ("final: the beta's per-user folder first, then the registry's entries in order") ;
    CHECK_EQ (FlagsText (p), std::string ("folder no, file no, create yes, ask yes")) ;
    CHECK_EQ (SourcesText (p), std::string ("3.8-beta C:\\Users\\u\\.povray\\3.8-beta\\ same ; "
                                            "v3.8-beta C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ini\\ same ; "
                                            "v3.7 C:\\Users\\u\\Documents\\POV-Ray\\v3.7\\ini\\ older")) ;
  }
  {
    FakeDisk disk ;
    disk.AddDir ("C:\\Users\\u\\.povray\\3.8-beta") ;
    disk.AddFile ("C:\\Users\\u\\Documents\\POV-Ray\\v3.7\\ini\\pvengine.ini") ;
    PlaceFacts f = Facts (disk) ;
    f.older.push_back (Older ("v3.7", "", "", false)) ;
    CHECK_CONTEXT ("final: the beta's per-user folder without a pvengine.ini is not a source") ;
    CHECK_EQ (SourcesText (Final (f)), std::string ("v3.7 C:\\Users\\u\\Documents\\POV-Ray\\v3.7\\ini\\ older")) ;
  }
  {
    FakeDisk disk ;
    disk.AddFile ("C:\\Users\\u\\.povray\\3.8\\pvengine.ini") ;
    PlaceFacts f = Facts (disk) ;
    Places p = Beta (f) ;
    CHECK_CONTEXT ("beta: the final's per-user folder is the other one of the generation") ;
    CHECK_EQ (FlagsText (p), std::string ("folder no, file no, create yes, ask yes")) ;
    CHECK_EQ (SourcesText (p), std::string ("3.8 C:\\Users\\u\\.povray\\3.8\\ same")) ;
  }

  // a 3.7 entry whose docPath\ini has no file but whose home\ini has one is found there
  {
    FakeDisk disk ;
    disk.AddDir ("D:\\Docs37\\ini") ;
    disk.AddFile ("D:\\pov37\\ini\\pvengine.ini") ;
    PlaceFacts f = Facts (disk) ;
    f.older.push_back (Older ("v3.7", "D:\\pov37", "D:\\Docs37", false)) ;
    Places p = Beta (f) ;
    CHECK_CONTEXT ("3.7: nothing under its DocPath, found under its home") ;
    CHECK_EQ (FlagsText (p), std::string ("folder no, file no, create yes, ask yes")) ;
    CHECK_EQ (SourcesText (p), std::string ("v3.7 D:\\pov37\\ini\\ older")) ;
  }
  {
    FakeDisk disk ;
    disk.AddFile ("D:\\pov37\\ini\\pvengine.ini") ;
    PlaceFacts f = Facts (disk) ;
    f.shellDocumentsDir = "" ;
    f.older.push_back (Older ("v3.7", "D:\\pov37", "", false)) ;
    CHECK_CONTEXT ("3.7 with no DocPath and no shell Documents folder: its home") ;
    CHECK_EQ (SourcesText (Beta (f)), std::string ("v3.7 D:\\pov37\\ini\\ older")) ;
  }
  {
    // a registry entry can be stale (a DocPath that names a folder long gone): the usual place under Documents is
    // looked at next, and only then the version's home
    FakeDisk disk ;
    disk.AddFile ("C:\\Users\\u\\Documents\\POV-Ray\\v3.7\\ini\\pvengine.ini") ;
    disk.AddFile ("D:\\pov37\\ini\\pvengine.ini") ;
    PlaceFacts f = Facts (disk) ;
    f.older.push_back (Older ("v3.7", "D:\\pov37", "D:\\Docs37", false)) ;
    CHECK_CONTEXT ("3.7 with a DocPath that holds nothing: Documents\\POV-Ray\\v3.7 is looked at next, before its home") ;
    CHECK_EQ (SourcesText (Beta (f)), std::string ("v3.7 C:\\Users\\u\\Documents\\POV-Ray\\v3.7\\ini\\ older")) ;

    f.older [0].home = "" ;
    CHECK_CONTEXT ("3.7 with a DocPath that holds nothing and no home: Documents\\POV-Ray\\v3.7") ;
    CHECK_EQ (SourcesText (Beta (f)), std::string ("v3.7 C:\\Users\\u\\Documents\\POV-Ray\\v3.7\\ini\\ older")) ;
  }

  // the order of the sources is the order of older; one source per entry
  {
    FakeDisk disk ;
    disk.AddFile ("D:\\Docs37\\ini\\pvengine.ini") ;
    disk.AddFile ("D:\\pov37\\ini\\pvengine.ini") ;
    disk.AddFile ("D:\\pov36\\ini\\pvengine.ini") ;
    PlaceFacts f = Facts (disk) ;
    f.older.push_back (Older ("v3.7", "D:\\pov37", "D:\\Docs37", false)) ;
    f.older.push_back (Older ("v3.6", "D:\\pov36", "", false)) ;
    CHECK_CONTEXT ("3.7 then 3.6; 3.7 has settings under both its DocPath and its home: only the DocPath's") ;
    CHECK_EQ (SourcesText (Beta (f)), std::string ("v3.7 D:\\Docs37\\ini\\ older ; v3.6 D:\\pov36\\ini\\ older")) ;

    PlaceFacts g = Facts (disk) ;
    g.older.push_back (f.older [1]) ;
    g.older.push_back (f.older [0]) ;
    CHECK_CONTEXT ("3.6 then 3.7: the sources in that order") ;
    CHECK_EQ (SourcesText (Beta (g)), std::string ("v3.6 D:\\pov36\\ini\\ older ; v3.7 D:\\Docs37\\ini\\ older")) ;
  }
  {
    FakeDisk disk ;
    disk.AddFile ("D:\\pov36\\ini\\pvengine.ini") ;
    PlaceFacts f = Facts (disk) ;
    f.older.push_back (Older ("v3.8-beta", "", "", true)) ;
    f.older.push_back (Older ("v3.7", "D:\\pov37", "D:\\Docs37", false)) ;
    f.older.push_back (Older ("v3.6", "D:\\pov36", "", false)) ;
    CHECK_CONTEXT ("entries with nothing found are passed over") ;
    CHECK_EQ (SourcesText (Beta (f)), std::string ("v3.6 D:\\pov36\\ini\\ older")) ;
  }
  {
    FakeDisk disk ;
    disk.AddFile ("D:\\pov37\\ini\\pvengine.ini") ;
    PlaceFacts f = Facts (disk) ;
    f.older.push_back (Older ("v3.7", "D:\\pov37", "", true)) ;
    CHECK_CONTEXT ("sameGeneration is as the entry says") ;
    CHECK_EQ (SourcesText (Beta (f)), std::string ("v3.7 D:\\pov37\\ini\\ same")) ;
  }
  {
    FakeDisk disk ;
    disk.AddFile ("C:\\Users\\u\\.povray\\3.8\\pvengine.ini") ;
    disk.AddFile ("C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ini\\pvengine.ini") ;
    disk.AddFile ("D:\\pov37\\ini\\pvengine.ini") ;
    PlaceFacts f = Facts (disk) ;
    f.older.push_back (Older ("v3.8-beta", "", "", true)) ;
    f.older.push_back (Older ("v3.7", "D:\\pov37", "", false)) ;
    Places p = Beta (f) ;
    CHECK_CONTEXT ("beta: all three kinds, nearest first") ;
    CHECK_EQ (AllText (p), std::string ("X:\\pov\\bin\\ (program's folder) | "
                                        "C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ (default) | "
                                        "C:\\Users\\u\\.povray\\3.8-beta\\ (user) | "
                                        "folder no, file no, create yes, ask yes | "
                                        "3.8 C:\\Users\\u\\.povray\\3.8\\ same ; "
                                        "v3.8-beta C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ini\\ same ; "
                                        "v3.7 D:\\pov37\\ini\\ older")) ;
  }
}

// ---------------------------------------------------------------------------------------------------------------
// Facts without the two functions: nothing exists.

TEST_GROUP (PlacesNoFunctions)
{
  PlaceFacts f ;
  f.programDir = "X:\\pov\\bin" ;
  f.userDir = "C:\\Users\\u" ;
  f.shellDocumentsDir = "C:\\Users\\u\\Documents" ;
  f.registryHome = "D:\\pov37" ;
  f.registryDocPath = "D:\\Docs37" ;
  f.unattended = false ;
  f.older.push_back (Older ("v3.7", "D:\\pov37", "D:\\Docs37", false)) ;
  CHECK_CONTEXT ("no dirExists and no fileExists") ;
  CHECK_EQ (AllText (Beta (f)), std::string ("X:\\pov\\bin\\ (program's folder) | "
                                             "C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ (default) | "
                                             "C:\\Users\\u\\.povray\\3.8-beta\\ (user) | "
                                             "folder no, file no, create yes, ask no | none")) ;
}

// ---------------------------------------------------------------------------------------------------------------
// The install date of a settings folder: its own if it has one; else the registry's, this build's own entry first and
// then the other build's, unless that is empty, not a number, or the constant the 3.7 beta installers wrote; else the
// present time. It is stored in the folder only when the folder had none.

namespace
{

std::string InstallText (const std::string &folder, const std::string &own, const std::string &other)
{
  InstallTime t = ChooseInstallTime (folder, own, other, "134270000000000000") ;
  return (t.value + (t.store ? " store" : " keep")) ;
}

} // namespace

TEST_GROUP (PlacesInstallTime)
{
  const std::string constant = "127782489198640000" ;

  CHECK_CONTEXT ("the folder has one: it stays, whatever the registry says") ;
  CHECK_EQ (InstallText ("134263357603830000", "134271756408030000", ""), std::string ("134263357603830000 keep")) ;
  CHECK_CONTEXT ("the folder's own value is not checked against the constant (left out on purpose in the agreed text)") ;
  CHECK_EQ (InstallText (constant, "134271756408030000", ""), constant + " keep") ;

  CHECK_CONTEXT ("the folder has none: the registry's entry of this build") ;
  CHECK_EQ (InstallText ("", "134263357603830000", "134271756408030000"), std::string ("134263357603830000 store")) ;
  CHECK_CONTEXT ("this build's entry is missing: the other build's") ;
  CHECK_EQ (InstallText ("", "", "134271756408030000"), std::string ("134271756408030000 store")) ;
  CHECK_CONTEXT ("this build's entry is the 3.7 beta constant: the other build's") ;
  CHECK_EQ (InstallText ("", constant, "134271756408030000"), std::string ("134271756408030000 store")) ;
  CHECK_CONTEXT ("both are the constant: the present time") ;
  CHECK_EQ (InstallText ("", constant, constant), std::string ("134270000000000000 store")) ;
  CHECK_CONTEXT ("the registry has none: the present time") ;
  CHECK_EQ (InstallText ("", "", ""), std::string ("134270000000000000 store")) ;
  CHECK_CONTEXT ("a registry value that is not a number counts as none") ;
  CHECK_EQ (InstallText ("", "yesterday", " 134271756408030000"), std::string ("134270000000000000 store")) ;
  CHECK_CONTEXT ("a folder value of spaces counts as none") ;
  CHECK_EQ (InstallText ("  ", "134263357603830000", ""), std::string ("134263357603830000 store")) ;
}

// ---------------------------------------------------------------------------------------------------------------
// A value of a settings file that names a file or folder inside the old settings folder is re-pointed to the same
// place inside the new one, after the old folder's files were copied; any other value stays as it is.

TEST_GROUP (PlacesRepoint)
{
  const std::string oldDir = "C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ini\\" ;
  const std::string newDir = "C:\\Users\\u\\.povray\\3.8-beta\\" ;

  CHECK_CONTEXT ("a file in the old folder") ;
  CHECK_EQ (Repoint (oldDir + "quickres.ini", oldDir, newDir), newDir + "quickres.ini") ;
  CHECK_CONTEXT ("a file in a sub-folder of it") ;
  CHECK_EQ (Repoint (oldDir + "sets\\My Presets.ini", oldDir, newDir), newDir + "sets\\My Presets.ini") ;
  CHECK_CONTEXT ("case and the kind of slash do not matter for the folder; the rest keeps its spelling") ;
  CHECK_EQ (Repoint ("c:/users/U/documents/pov-ray/V3.8-BETA/INI/QuickRes.INI", oldDir, newDir), newDir + "QuickRes.INI") ;
  CHECK_CONTEXT ("the folders may be given without their final separator") ;
  CHECK_EQ (Repoint (oldDir + "quickres.ini", "C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ini", "C:\\Users\\u\\.povray\\3.8-beta"),
            newDir + "quickres.ini") ;

  CHECK_CONTEXT ("the old folder itself, written without a final separator, becomes the new one written likewise") ;
  CHECK_EQ (Repoint ("C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ini", oldDir, newDir), std::string ("C:\\Users\\u\\.povray\\3.8-beta")) ;
  CHECK_CONTEXT ("the old folder itself with its final separator") ;
  CHECK_EQ (Repoint (oldDir, oldDir, newDir), newDir) ;

  CHECK_CONTEXT ("a file elsewhere stays") ;
  CHECK_EQ (Repoint ("D:\\scenes\\my.ini", oldDir, newDir), std::string ("D:\\scenes\\my.ini")) ;
  CHECK_CONTEXT ("a folder whose name only begins like the old one is another folder") ;
  CHECK_EQ (Repoint ("C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ini-old\\quickres.ini", oldDir, newDir),
            std::string ("C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ini-old\\quickres.ini")) ;
  CHECK_CONTEXT ("the folder above the old one stays") ;
  CHECK_EQ (Repoint ("C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta", oldDir, newDir), std::string ("C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta")) ;
  CHECK_CONTEXT ("an empty value stays empty") ;
  CHECK_EQ (Repoint ("", oldDir, newDir), std::string ("")) ;
  CHECK_CONTEXT ("with no old folder nothing is re-pointed") ;
  CHECK_EQ (Repoint ("C:\\x\\quickres.ini", "", newDir), std::string ("C:\\x\\quickres.ini")) ;
}

// ---------------------------------------------------------------------------------------------------------------
// How a source of older settings is named in the question: the registry key or the per-user sub-folder as words.

TEST_GROUP (PlacesVersionLabel)
{
  CHECK_EQ (VersionLabel ("v3.8-beta"), std::string ("3.8 beta")) ;
  CHECK_EQ (VersionLabel ("3.8-beta"), std::string ("3.8 beta")) ;
  CHECK_EQ (VersionLabel ("v3.8"), std::string ("3.8")) ;
  CHECK_EQ (VersionLabel ("3.8"), std::string ("3.8")) ;
  CHECK_EQ (VersionLabel ("v3.7"), std::string ("3.7")) ;
  CHECK_EQ (VersionLabel ("V3.6"), std::string ("3.6")) ;
  CHECK_CONTEXT ("a name that is not of that form is shown as it is") ;
  CHECK_EQ (VersionLabel ("vintage"), std::string ("vintage")) ;
  CHECK_EQ (VersionLabel (""), std::string ("")) ;
}

// ---------------------------------------------------------------------------------------------------------------
// Which version was here before this one: from what each version has left in the settings file.

TEST_GROUP (PlacesVersionBefore)
{
  static const struct
  {
    const char                  *Name ;
    std::vector<std::string>    Stored ;
    const char                  *Now ;
    const char                  *Before ;
  } cases [] =
  {
    { "nothing is stored",                      { },                                                                                  "3.8.0-beta.3", "" },
    { "no entry has a text",                    { "", "", "" },                                                                       "3.8.0-beta.3", "" },
    { "3.7",                                    { "", "3.7.0.msvc10.win64" },                                                         "3.8.0-beta.3", "3.7.0" },
    { "a patch of 3.7",                         { "3.7.0.msvc10.win64", "3.7.0.8.msvc14.win64" },                                     "3.8.0-beta.3", "3.7.0.8" },
    { "a beta of 3.7.1",                        { "3.7.1-beta.3+av123.msvc14.win64" },                                                "3.8.0-beta.3", "3.7.1-beta.3" },
    { "beta 1",                                 { "3.8.0-beta.1+msvc14.win64" },                                                      "3.8.0-beta.3", "3.8.0-beta.1" },
    { "beta 2",                                 { "3.8.0-beta.2+msvc14.win64" },                                                      "3.8.0-beta.3", "3.8.0-beta.2" },
    { "beta 2, built by somebody else",         { "3.8.0-beta.2.unofficial+msvc14.win64" },                                           "3.8.0-beta.3", "3.8.0-beta.2.unofficial" },
    { "a build between two releases",           { "3.8.0-dev.unofficial+20261231.0855.934d1bd7.modified.msvc14.win64" },              "3.8.0-beta.3", "3.8.0-dev.unofficial" },
    // settings that came from 3.7 to a beta have both: the beta was the later one
    { "beta 2 after 3.7",                       { "3.8.0-beta.2+msvc14.win64", "3.7.0.msvc10.win64" },                                "3.8.0-beta.3", "3.8.0-beta.2" },
    { "the same, in the final version",         { "3.7.0.msvc10.win64", "3.8.0-beta.4+msvc14.win64" },                                "3.8.0",        "3.8.0-beta.4" },
    // another build of this very version is not before it
    { "this version and 3.7",                   { "3.8.0-beta.3+20270103.1200.a1b2c3d4.msvc14.win64", "3.7.0.msvc10.win64" },         "3.8.0-beta.3", "3.7.0" },
    { "this version alone",                     { "3.8.0-beta.3+msvc14.win32" },                                                      "3.8.0-beta.3", "" },
    // of two with the same numbers it is the first: the caller asks for this program's own entry before the others
    { "3.8.1 after 3.8.0 and its beta",         { "3.8.0+msvc14.win64", "3.8.0-beta.4+msvc14.win64" },                                "3.8.1",        "3.8.0" },
    { "a patch of the final version",           { "3.8.0+msvc14.win64" },                                                             "3.8.0.1",      "3.8.0" },
    { "that patch itself",                      { "3.8.0.1+msvc14.win32" },                                                           "3.8.0.1",      "" },
    { "the numbers are compared as numbers",    { "3.9.0", "3.10.0" },                                                                "3.11.0",       "3.10.0" },
    { "somebody went back to an older one",     { "3.8.0-beta.4+msvc14.win64" },                                                      "3.8.0-beta.3", "3.8.0-beta.4" },
    { "what is no version",                     { "[unknown]", "v3.7", "3", "x3.7.0", " 3.7.0" },                                     "3.8.0-beta.3", "" },
    { "a version with something behind it",     { "3.8.0-beta.2 & more", "3.7.0;" },                                                  "3.8.0-beta.3", "3.8.0-beta.2" },
    { "a hyphen with nothing behind it",        { "3.8.0-" },                                                                         "3.8.0-beta.3", "3.8.0" },
  } ;

  for (const auto &c : cases)
  {
    CHECK_CONTEXT ("%s", c.Name) ;
    CHECK_EQ (VersionBefore (c.Stored, c.Now), std::string (c.Before)) ;
  }
}

// ---------------------------------------------------------------------------------------------------------------
// A whole settings file after its folder was copied: every value that names something inside the old folder is
// re-pointed, and nothing else in the text changes.

TEST_GROUP (PlacesRepointText)
{
  const std::string oldDir = "C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ini\\" ;
  const std::string newDir = "C:\\Users\\u\\.povray\\3.8-beta\\" ;
  size_t changed = 99 ;

  CHECK_CONTEXT ("the two entries of pvengine.ini that point into the settings folder, and one that does not") ;
  std::string in =
    "[General]\r\n"
    "LastINIPath=C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ini\r\n"
    "SecondaryINIFile=C:\\Users\\u\\Documents\\POV-Ray\\v3.8-beta\\ini\\quickres.ini\r\n"
    "LastRenderPath=D:\\scenes\r\n" ;
  std::string out =
    "[General]\r\n"
    "LastINIPath=C:\\Users\\u\\.povray\\3.8-beta\r\n"
    "SecondaryINIFile=C:\\Users\\u\\.povray\\3.8-beta\\quickres.ini\r\n"
    "LastRenderPath=D:\\scenes\r\n" ;
  CHECK_EQ (RepointSettingsText (in, oldDir, newDir, &changed), out) ;
  CHECK_EQ ((int) changed, 2) ;

  CHECK_CONTEXT ("a file the editor had open: the numbers after its name stay") ;
  CHECK_EQ (RepointSettingsText ("File0=" + oldDir + "povray.ini,1,1,0,0,8,2\n", oldDir, newDir, &changed),
            "File0=" + newDir + "povray.ini,1,1,0,0,8,2\n") ;
  CHECK_EQ ((int) changed, 1) ;

  CHECK_CONTEXT ("blanks around a value stay, and a value in double quotes is re-pointed inside them") ;
  CHECK_EQ (RepointSettingsText ("A = " + oldDir + "a.ini \nB=\"" + oldDir + "b c.ini\"\n", oldDir, newDir, &changed),
            "A = " + newDir + "a.ini \nB=\"" + newDir + "b c.ini\"\n") ;
  CHECK_EQ ((int) changed, 2) ;

  CHECK_CONTEXT ("comments, section headings, lines without '=' and the name before the '=' stay") ;
  in = "; old=" + oldDir + "x\n[S=" + oldDir + "x]\n" + oldDir + "x\n" + oldDir + "name=1\n" ;
  CHECK_EQ (RepointSettingsText (in, oldDir, newDir, &changed), in) ;
  CHECK_EQ ((int) changed, 0) ;

  CHECK_CONTEXT ("line ends are kept as they are, a last line without one too") ;
  CHECK_EQ (RepointSettingsText ("A=" + oldDir + "a\r\nB=" + oldDir + "b\nC=" + oldDir + "c", oldDir, newDir),
            "A=" + newDir + "a\r\nB=" + newDir + "b\nC=" + newDir + "c") ;

  CHECK_CONTEXT ("only what follows the first '=' of a line is the value") ;
  CHECK_EQ (RepointSettingsText ("Cmd=x=" + oldDir + "a\n", oldDir, newDir, &changed), "Cmd=x=" + oldDir + "a\n") ;
  CHECK_EQ ((int) changed, 0) ;

  CHECK_CONTEXT ("nothing points into the old folder: the same text; an empty text stays empty") ;
  CHECK_EQ (RepointSettingsText ("[General]\nRunCount=3\n", oldDir, newDir, &changed), std::string ("[General]\nRunCount=3\n")) ;
  CHECK_EQ ((int) changed, 0) ;
  CHECK_EQ (RepointSettingsText ("", oldDir, newDir, &changed), std::string ("")) ;
  CHECK_EQ ((int) changed, 0) ;
}

//------------------------------------------------------------------------------------------------------------------------
// The Tools menu's file, copied from a beta's settings folder: there "%pini\" (the documents folder, and ini in it) was the
// settings folder. It has a letter of its own, %I, which is right wherever the settings are.

TEST_GROUP (PlacesRepointTools)
{
  size_t changed = 99 ;

  CHECK_CONTEXT ("the entries that the installed file had, with its line ends") ;
  std::string in =
    "[Menu]\r\n"
    "Item0=Edit &master POVRAY.INI\r\n"
    "\r\n"
    "[Command]\r\n"
    "Item0=$e %pini\\povray.ini\r\n"
    "Item1=$e %pini\\pvengine.ini\r\n"
    "Item2=$e %r\r\n"
    "Item6=$e %I\\user-keywords.txt\r\n"
    "Item7=$s %pscenes\\\r\n" ;
  std::string out =
    "[Menu]\r\n"
    "Item0=Edit &master POVRAY.INI\r\n"
    "\r\n"
    "[Command]\r\n"
    "Item0=$e %Ipovray.ini\r\n"
    "Item1=$e %Ipvengine.ini\r\n"
    "Item2=$e %r\r\n"
    "Item6=$e %I\\user-keywords.txt\r\n"
    "Item7=$s %pscenes\\\r\n" ;
  CHECK_EQ (RepointToolsText (in, &changed), out) ;
  CHECK_EQ ((int) changed, 2) ;

  CHECK_CONTEXT ("the letter and the folder in any case, either slash, more than one in a line, a last line without an end") ;
  CHECK_EQ (RepointToolsText ("Item3=notepad.exe \"%PINI/a.ini\" \"%pIni\\b c.ini\"", &changed), "Item3=notepad.exe \"%Ia.ini\" \"%Ib c.ini\"") ;
  CHECK_EQ ((int) changed, 2) ;

  CHECK_CONTEXT ("another folder below the documents, and a percent sign that is only that, stay") ;
  in = "Item1=$e %pinis\\a.ini\nItem2=$e %pini\nItem3=x %%pini\\a.ini\nItem4=x %%%pini\\a.ini\nItem5=100%\nItem6=%" ;
  out = "Item1=$e %pinis\\a.ini\nItem2=$e %pini\nItem3=x %%pini\\a.ini\nItem4=x %%%Ia.ini\nItem5=100%\nItem6=%" ;
  CHECK_EQ (RepointToolsText (in, &changed), out) ;
  CHECK_EQ ((int) changed, 1) ;

  CHECK_CONTEXT ("comments stay as they are") ;
  in = "# %pini\\a.ini\n  ; %pini\\b.ini\nItem1=100%\n# %pini\\c.ini\n" ;
  CHECK_EQ (RepointToolsText (in, &changed), in) ;
  CHECK_EQ ((int) changed, 0) ;
  CHECK_EQ (RepointToolsText ("", &changed), std::string ("")) ;
  CHECK_EQ ((int) changed, 0) ;
}

TEST_GROUP (PlacesInside)
{
  static const struct { const char *Name ; const char *Folder ; const char *Dir ; bool Inside ; } cases [] =
  {
    { "the folder itself",              "C:\\Users\\u\\.povray\\3.8",         "C:\\Users\\u\\.povray\\3.8\\",       true },
    { "both without a separator",       "C:\\Users\\u\\.povray\\3.8",         "C:\\Users\\u\\.povray\\3.8",         true },
    { "a folder in it",                 "C:\\Users\\u\\.povray\\3.8\\a\\b\\", "C:\\Users\\u\\.povray\\3.8",         true },
    { "one above",                      "C:\\Users\\u\\.povray\\",            "C:\\Users\\u\\.povray\\3.8\\",       false },
    { "one that begins the same way",   "C:\\Users\\u\\.povray\\3.8-beta\\",  "C:\\Users\\u\\.povray\\3.8\\",       false },
    { "other letters, other slashes",   "c:/users/U/.POVRAY/3.8/x",           "C:\\Users\\u\\.povray\\3.8\\",       true },
    { "another drive",                  "D:\\Users\\u\\.povray\\3.8\\",       "C:\\Users\\u\\.povray\\3.8\\",       false },
    { "a drive",                        "D:\\pictures",                       "D:\\",                               true },
    { "no folder",                      "",                                   "C:\\Users\\u\\.povray\\3.8\\",       false },
    { "in no folder",                   "C:\\a",                              "",                                   false },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    CHECK_CONTEXT ("%s", cases [i].Name) ;
    CHECK_EQ (InsideFolder (cases [i].Folder, cases [i].Dir), cases [i].Inside) ;
  }
}
