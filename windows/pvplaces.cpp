//******************************************************************************
///
/// @file windows/pvplaces.cpp
///
/// The choice of home, documents and settings folder (see pvplaces.h).
/// Standard C++ only, so that the unit tests compile it as it is.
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

#include "pvplaces.h"

#include <algorithm>
#include <cctype>
#include <cstring>

namespace povwin
{

namespace
{

// A folder's name with backslashes only and one final backslash; empty stays empty.
std::string Folder (const std::string &name)
{
  if (name.empty ())
    return (name) ;
  std::string folder = name ;
  for (size_t i = 0 ; i < folder.size () ; i++)
    if (folder [i] == '/')
      folder [i] = '\\' ;
  while (!folder.empty () && folder [folder.size () - 1] == '\\')
    folder.erase (folder.size () - 1) ;
  return (folder + "\\") ;
}

// The folder above a folder (both ending in a backslash); empty if it has none, as a drive's root has none.
std::string Parent (const std::string &folder)
{
  if (folder.size () < 2)
    return ("") ;
  size_t s = folder.find_last_of ('\\', folder.size () - 2) ;
  if (s == std::string::npos)
    return ("") ;
  return (folder.substr (0, s + 1)) ;
}

// Whether a folder (ending in a backslash) exists. The function is given it without the backslash, except a drive's
// root ("X:\"), since "X:" alone names the drive's current folder.
bool DirExists (const PlaceFacts &facts, const std::string &folder)
{
  if (!facts.dirExists || folder.empty ())
    return (false) ;
  std::string name = folder ;
  if (name.size () > 1 && name [name.size () - 1] == '\\' && name [name.size () - 2] != ':')
    name.erase (name.size () - 1) ;
  return (facts.dirExists (name)) ;
}

bool FileExists (const PlaceFacts &facts, const std::string &name)
{
  return (facts.fileExists && !name.empty () && facts.fileExists (name)) ;
}

// whether a folder (ending in a backslash) holds a sub-folder help, sounds or tiles
bool HasStandardFolders (const PlaceFacts &facts, const std::string &folder)
{
  return (DirExists (facts, folder + "help") || DirExists (facts, folder + "sounds") || DirExists (facts, folder + "tiles")) ;
}

// whether a folder (ending in a backslash) holds a pvengine.ini
bool HoldsIni (const PlaceFacts &facts, const std::string &folder)
{
  return (!folder.empty () && FileExists (facts, folder + "pvengine.ini")) ;
}

SettingsSource Source (const std::string &name, const std::string &dir, bool sameGeneration)
{
  SettingsSource s ;
  s.name = name ;
  s.dir = dir ;
  s.sameGeneration = sameGeneration ;
  return (s) ;
}

}

Places ChoosePlaces (const PlaceFacts& facts, const std::string& dirVersion, const std::string& generation, bool isBeta)
{
  Places        p ;
  std::string   program = Folder (facts.programDir) ;
  std::string   given = Folder (facts.givenSettingsDir) ;
  std::string   user = Folder (facts.userDir) ;
  std::string   shellDocuments = Folder (facts.shellDocumentsDir) ;
  std::string   registryHome = Folder (facts.registryHome) ;
  std::string   registryDocPath = Folder (facts.registryDocPath) ;
  std::string   parent = Parent (program) ;

  // home: the program's own place first; the registry only without /INIDIR, and only if it is right for this machine
  if (!parent.empty () && HasStandardFolders (facts, parent))
  {
    p.home = parent ;
    p.homeFrom = kHomeProgramParent ;
  }
  else if (given.empty () && !registryHome.empty () && HasStandardFolders (facts, registryHome))
  {
    p.home = registryHome ;
    p.homeFrom = kHomeRegistry ;
  }
  else
  {
    p.home = program ;
    p.homeFrom = kHomeProgramDir ;
  }

  // documents
  if (given.empty () && !registryDocPath.empty () && DirExists (facts, registryDocPath))
  {
    p.documents = registryDocPath ;
    p.documentsFrom = kDocsRegistry ;
  }
  else if (!shellDocuments.empty ())
  {
    p.documents = shellDocuments + "POV-Ray\\v" + dirVersion + "\\" ;
    p.documentsFrom = kDocsDefault ;
  }
  else
  {
    p.documents = p.home ;
    p.documentsFrom = kDocsNone ;
  }

  // settings
  if (!given.empty ())
  {
    p.settings = given ;
    p.settingsFrom = kSettingsGiven ;
  }
  else if (!user.empty ())
  {
    p.settings = user + ".povray\\" + dirVersion + "\\" ;
    p.settingsFrom = kSettingsUser ;
  }
  else
  {
    p.settings = p.documents + "ini\\" ;
    p.settingsFrom = kSettingsDocuments ;
  }
  p.settingsDirExists = DirExists (facts, p.settings) ;
  p.settingsFileExists = HoldsIni (facts, p.settings) ;
  p.mayCreate = !facts.unattended ;

  // the question about older settings, and where they are
  p.askTakeOver = false ;
  if (given.empty () && p.settingsFrom == kSettingsUser && !facts.unattended && !p.settingsDirExists)
  {
    std::string other = isBeta ? generation : generation + "-beta" ;
    std::string otherDir = user + ".povray\\" + other + "\\" ;
    if (HoldsIni (facts, otherDir))
      p.sources.push_back (Source (other, otherDir, true)) ;

    for (size_t i = 0 ; i < facts.older.size () ; i++)
    {
      const OlderVersion &o = facts.older [i] ;
      // the first of three places that holds a pvengine.ini; a registry entry may be stale, so each is looked at
      std::string dir ;
      if (!o.docPath.empty ())
        dir = Folder (o.docPath) + "ini\\" ;
      if (!HoldsIni (facts, dir) && !shellDocuments.empty ())
        dir = shellDocuments + "POV-Ray\\" + o.name + "\\ini\\" ;
      if (!HoldsIni (facts, dir) && !o.home.empty ())
        dir = Folder (o.home) + "ini\\" ;
      if (HoldsIni (facts, dir))
        p.sources.push_back (Source (o.name, dir, o.sameGeneration)) ;
    }
    p.askTakeOver = !p.sources.empty () ;
  }

  return (p) ;
}

namespace
{

// a registry install time that can be taken over: a number, and not the constant of the 3.7 beta installers
bool UsableInstallTime (const std::string &text)
{
  if (text.empty () || text == "127782489198640000")
    return (false) ;
  for (size_t i = 0 ; i < text.size () ; i++)
    if (text [i] < '0' || text [i] > '9')
      return (false) ;
  return (true) ;
}

}

InstallTime ChooseInstallTime (const std::string& folderValue, const std::string& registryOwn, const std::string& registryOther, const std::string& now)
{
  InstallTime   t ;

  t.store = folderValue.find_first_not_of (" \t") == std::string::npos ;
  if (!t.store)
    t.value = folderValue ;
  else if (UsableInstallTime (registryOwn))
    t.value = registryOwn ;
  else if (UsableInstallTime (registryOther))
    t.value = registryOther ;
  else
    t.value = now ;
  return (t) ;
}

std::string Repoint (const std::string& value, const std::string& oldDir, const std::string& newDir)
{
  std::string   oldFolder = Folder (oldDir) ;
  std::string   newFolder = Folder (newDir) ;

  if (value.empty () || oldFolder.empty () || newFolder.empty ())
    return (value) ;

  // the old folder without its final backslash must begin the value ...
  size_t n = oldFolder.size () - 1 ;
  if (value.size () < n)
    return (value) ;
  for (size_t i = 0 ; i < n ; i++)
  {
    char a = value [i] == '/' ? '\\' : (char) tolower ((unsigned char) value [i]) ;
    if (a != (char) tolower ((unsigned char) oldFolder [i]))
      return (value) ;
  }

  // ... and end there, or go on with a separator: "ini-old" is not inside "ini"
  if (value.size () == n)
    return (newFolder.substr (0, newFolder.size () - 1)) ;
  if (value [n] != '\\' && value [n] != '/')
    return (value) ;
  return (newFolder + value.substr (n + 1)) ;
}

std::string RepointSettingsText (const std::string& text, const std::string& oldDir, const std::string& newDir, size_t *changed)
{
  std::string   result ;
  size_t        count = 0 ;
  size_t        pos = 0 ;

  while (pos < text.size ())
  {
    // one line, with its end ("\n" or "\r\n") kept apart
    size_t stop = text.find ('\n', pos) ;
    size_t next = stop == std::string::npos ? text.size () : stop + 1 ;
    size_t end = stop == std::string::npos ? text.size () : stop ;
    if (end > pos && stop != std::string::npos && text [end - 1] == '\r')
      end-- ;

    size_t first = pos ;
    while (first < end && (text [first] == ' ' || text [first] == '\t'))
      first++ ;
    size_t equals = first < end && text [first] != ';' && text [first] != '[' ? text.find ('=', first) : std::string::npos ;
    if (equals == std::string::npos || equals >= end)
    {
      result.append (text, pos, next - pos) ;
      pos = next ;
      continue ;
    }

    // the value without the blanks around it, and without the double quote it may begin with
    size_t from = equals + 1 ;
    size_t to = end ;
    while (from < to && (text [from] == ' ' || text [from] == '\t'))
      from++ ;
    while (to > from && (text [to - 1] == ' ' || text [to - 1] == '\t'))
      to-- ;
    if (from < to && text [from] == '"')
      from++ ;
    std::string value = text.substr (from, to - from) ;
    std::string moved = Repoint (value, oldDir, newDir) ;
    if (moved != value)
      count++ ;
    result.append (text, pos, from - pos) ;
    result += moved ;
    result.append (text, to, next - to) ;
    pos = next ;
  }
  if (changed != NULL)
    *changed = count ;
  return (result) ;
}

std::string RepointToolsText (const std::string& text, size_t *changed)
{
  std::string   result ;
  size_t        count = 0 ;
  bool          begins = true ;                     // nothing but blanks in the line so far
  bool          comment = false ;

  for (size_t i = 0 ; i < text.size () ; )
  {
    const char *s = text.c_str () + i ;             // (ends in a zero, so looking ahead is safe)
    size_t      n = 1 ;

    if (*s == '\n')
    {
      begins = true ;
      comment = false ;
    }
    else if (begins && *s != ' ' && *s != '\t')
    {
      begins = false ;
      comment = *s == '#' || *s == ';' ;
    }
    if (*s == '%' && !comment)
    {
      if (_strnicmp (s, "%pini", 5) == 0 && (s [5] == '\\' || s [5] == '/'))
      {
        result += "%I" ;
        count++ ;
        i += 6 ;
        continue ;
      }
      if (s [1] == '%')                             // two of them stand for one, and the second begins nothing
        n = 2 ;
    }
    result.append (s, n) ;
    i += n ;
  }
  if (changed != NULL)
    *changed = count ;
  return (result) ;
}

bool InsideFolder (const std::string& folder, const std::string& dir)
{
  std::string   inner = Folder (folder) ;
  std::string   outer = Folder (dir) ;

  return (!outer.empty () && inner.size () >= outer.size () && _strnicmp (inner.c_str (), outer.c_str (), outer.size ()) == 0) ;
}

std::string VersionBefore (const std::vector<std::string>& stored, const std::string& now)
{
  enum { kNumbers = 4 } ;                           // "3.8.0", and "3.8.0.1" for a patch of it
  std::string           before ;
  int                   beforeNumbers [kNumbers] = { } ;

  for (const std::string& text : stored)
  {
    static const char   letters [] = "0123456789.ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz" ;
    int                 numbers [kNumbers] = { } ;
    int                 count = 0 ;
    size_t              at = 0 ;

    // the numbers: "3.7.0", and not the point behind them
    while (count < kNumbers && at < text.size () && text [at] >= '0' && text [at] <= '9')
    {
      for ( ; at < text.size () && text [at] >= '0' && text [at] <= '9' ; at++)
        numbers [count] = numbers [count] < 100000 ? numbers [count] * 10 + (text [at] - '0') : numbers [count] ;
      if (++count < kNumbers && at + 1 < text.size () && text [at] == '.' && text [at + 1] >= '0' && text [at + 1] <= '9')
        at++ ;
      else
        break ;
    }
    if (count < 2)
      continue ;
    // and what comes before its release: "-beta.2"
    if (at + 1 < text.size () && text [at] == '-' && text [at + 1] != '\0' && strchr (letters, text [at + 1]) != NULL)
      for (at++ ; at < text.size () && text [at] != '\0' && strchr (letters, text [at]) != NULL ; at++)
        ;
    const std::string   version = text.substr (0, at) ;
    if (version != now && (before.empty () || std::lexicographical_compare (beforeNumbers, beforeNumbers + kNumbers, numbers, numbers + kNumbers)))
    {
      before = version ;
      std::copy (numbers, numbers + kNumbers, beforeNumbers) ;
    }
  }
  return (before) ;
}

std::string VersionLabel (const std::string& name)
{
  std::string   text = name ;

  if (text.size () >= 2 && (text [0] == 'v' || text [0] == 'V') && text [1] >= '0' && text [1] <= '9')
    text.erase (0, 1) ;
  if (text.empty () || text [0] < '0' || text [0] > '9')
    return (name) ;
  for (size_t i = 0 ; i < text.size () ; i++)
    if (text [i] == '-')
      text [i] = ' ' ;
  return (text) ;
}

}
