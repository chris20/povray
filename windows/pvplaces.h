//******************************************************************************
///
/// @file windows/pvplaces.h
///
/// Where the program's own files (help, sounds), the documents and the
/// settings are, and whether the question about taking over an older
/// version's settings is due: one function of the facts of the machine, so
/// that it can be checked with made-up facts. Standard C++ only.
///
/// @copyright
/// @parblock
///
/// Persistence of Vision Ray Tracer ('POV-Ray') version 3.8.
/// Copyright 1991-2018 Persistence of Vision Raytracer Pty. Ltd.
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

#ifndef POVWIN_PVPLACES_H
#define POVWIN_PVPLACES_H

#include <functional>
#include <string>
#include <vector>

namespace povwin
{

// an installation as the registry describes it; the caller lists them nearest first
struct OlderVersion
{
  std::string   name ;                              // its key: "v3.8-beta", "v3.8", "v3.7", "v3.6"
  std::string   home ;                              // its "Home" value; empty if none
  std::string   docPath ;                           // its "DocPath" value; empty if none
  bool          sameGeneration ;                    // its settings files are this program's own format: copied whole when taken over
} ;

// What the machine says: WinMain gathers it, a test makes it up. A folder may be written with or without a final
// separator, and with forward slashes or backslashes.
struct PlaceFacts
{
  std::string   programDir ;                        // the folder the program file is in
  std::string   givenSettingsDir ;                  // the folder that followed /INIDIR, absolute; empty if the switch was not given
  std::string   userDir ;                           // the user's home folder (%USERPROFILE%); empty if unknown
  std::string   shellDocumentsDir ;                 // the shell's Documents folder; empty if unknown
  std::string   registryHome ;                      // "Home" under this version's own key; empty if none
  std::string   registryDocPath ;                   // "DocPath" under this version's own key; empty if none
  std::vector<OlderVersion> older ;                 // candidates for a take-over, nearest first (this version's own key may be among them)
  bool          unattended ;                        // /EXIT, /DEMO or /BENCHMARK

  // Whether a folder exists, given its name without a final backslash (a drive's root keeps it: "X:\"), and whether a
  // file exists, given its full name. All names asked about use backslashes. A function that is not set answers false.
  std::function<bool (const std::string&)> dirExists ;
  std::function<bool (const std::string&)> fileExists ;
} ;

// settings of another version that could be taken over
struct SettingsSource
{
  std::string   name ;                              // the key ("v3.7"), or the per-user sub-folder's name ("3.8-beta"); the caller makes the question's text
  std::string   dir ;                               // the folder that holds its pvengine.ini, ending in a separator
  bool          sameGeneration ;                    // copy the folder's files whole; else take over as cloneOldIni does today
} ;

enum HomeFrom     { kHomeProgramParent, kHomeRegistry, kHomeProgramDir } ;
enum DocsFrom     { kDocsRegistry, kDocsDefault, kDocsNone } ;
enum SettingsFrom { kSettingsGiven, kSettingsUser, kSettingsDocuments } ;

// Every folder in it ends in one backslash, whatever the facts had.
struct Places
{
  std::string   home ;                              // the program's own files (help, sounds)
  HomeFrom      homeFrom ;
  std::string   documents ;
  DocsFrom      documentsFrom ;
  std::string   settings ;
  SettingsFrom  settingsFrom ;
  bool          settingsDirExists ;                 // the folder is there
  bool          settingsFileExists ;                // it holds a pvengine.ini
  bool          mayCreate ;                         // folders and files may be made at this start: false in an unattended start
  bool          askTakeOver ;                       // the question about older settings is due at this start
  std::vector<SettingsSource> sources ;             // older settings found, nearest first; filled only when askTakeOver
} ;

// The rules. "Standard folders": the folder holds a sub-folder help, sounds or tiles.
//
// Home: the parent of the program's folder if it has the standard folders (kHomeProgramParent). Else, only without
// /INIDIR, the registry's Home if it is set and has the standard folders (kHomeRegistry). Else the program's folder
// (kHomeProgramDir). A registry entry never stops the program and never wins over the program's own place.
//
// Documents: without /INIDIR, the registry's DocPath if it is set and that folder exists (kDocsRegistry). Else, when
// the shell's Documents folder is known, POV-Ray\v<dirVersion>\ in it, whether it exists or not (kDocsDefault; the
// caller makes it when mayCreate). Else the same folder as home (kDocsNone).
//
// Settings: the /INIDIR folder (kSettingsGiven). Else, when the user's folder is known, .povray\<dirVersion>\ in it
// (kSettingsUser). Else ini\ in the documents folder (kSettingsDocuments, the place of old, as a last resort).
// settingsDirExists and settingsFileExists come from the two functions of the facts; mayCreate is !unattended.
//
// The question (askTakeOver) is due only when all hold: no /INIDIR; the settings are in the per-user folder; the start
// is not unattended; that folder does not exist; and at least one source is found. The sources, nearest first:
//   1. the other per-user folder of this generation, if it holds a pvengine.ini: .povray\<generation>\ in a beta,
//      .povray\<generation>-beta\ otherwise; named by that sub-folder's name, of the same generation.
//   2. then each of the older versions in the order given: the first of <docPath>\ini\ (if its docPath is set),
//      POV-Ray\<name>\ini\ in the shell's Documents folder (if that is known) and <home>\ini\ (if its home is set)
//      that holds a pvengine.ini; a registry entry may be stale, so each is looked at. At most one source for each;
//      sameGeneration as it says.
// When the question is not due, sources is empty.
//
// dirVersion: "3.8-beta" in a beta, "3.8" otherwise (POVWIN_DIR_VERSION_STRING); generation: "3.8"; isBeta:
// POVRAY_IS_BETA.
Places ChoosePlaces (const PlaceFacts& facts, const std::string& dirVersion, const std::string& generation, bool isBeta) ;

// The install date of a settings folder (it marks the update request, so that one user keeps one mark): the folder's
// own value if it has one. Else the registry's, of this build's own entry or failing that of the other build's
// (InstallTime64, InstallTime32), unless that is empty, not a number, or the constant the 3.7 beta installers wrote
// (127782489198640000, 5 Dec 2005). Else the present time. All four are numbers as text; a folder value of nothing
// but spaces counts as none.
struct InstallTime
{
  std::string   value ;
  bool          store ;                             // the folder had none: the value is to be written into it
} ;

InstallTime ChooseInstallTime (const std::string& folderValue, const std::string& registryOwn, const std::string& registryOther, const std::string& now) ;

// A value of a settings file that names a file or folder inside oldDir, re-pointed to the same place inside newDir;
// any other value is returned as it is. For use after a settings folder's files were copied whole: what pointed into
// the old folder then points to the copy. The two folders may be written with or without a final separator. oldDir is
// matched without regard to case and to the kind of slash; the rest of the value keeps its spelling. A value that is
// the old folder itself becomes the new one, with a final separator only if the value had one.
std::string Repoint (const std::string& value, const std::string& oldDir, const std::string& newDir) ;

// The text of a settings file with every value that names something inside oldDir re-pointed (Repoint). A value is
// what follows the first '=' of a line, without the blanks around it; one that begins with a double quote is
// re-pointed inside the quotes. Comments (';'), section headings and lines without '=' stay as they are, and so does
// everything else, byte for byte, the line ends too. `changed`, if given, gets the number of values re-pointed.
std::string RepointSettingsText (const std::string& text, const std::string& oldDir, const std::string& newDir, size_t *changed = NULL) ;

// The text of a Tools menu file (pvtools.ini) for a settings folder that is not ini in the documents folder: "%pini\" in a
// command, which named the settings folder as long as it was there, becomes "%I", which names it wherever it is. Comments
// ('#' and ';') stay, and so does everything else, byte for byte. `changed`, if given, gets the number of places changed.
std::string RepointToolsText (const std::string& text, size_t *changed = NULL) ;

// Whether a folder is `dir` or lies in it, however deep. Neither has to exist or to end in a separator; upper and lower
// case and the two slashes are the same.
bool InsideFolder (const std::string& folder, const std::string& dir) ;

// The version that was here before this one, from the texts that the versions have left in the settings ("VersionNo64",
// "BetaVersionNo64" and so on: each writes its own there at its end). It is the newest of them that is not `now`, and of
// two with the same numbers the first. What a text has behind the version itself is left out, so that
// "3.8.0-beta.2+msvc14.win64" gives "3.8.0-beta.2" and "3.7.0.msvc10.win64" gives "3.7.0". Empty if there is none.
std::string VersionBefore (const std::vector<std::string>& stored, const std::string& now) ;

// A source's name as words, for the question: "v3.8-beta" and "3.8-beta" give "3.8 beta", "v3.7" gives "3.7". A name
// that is not of that form is returned as it is.
std::string VersionLabel (const std::string& name) ;

}

#endif // POVWIN_PVPLACES_H
