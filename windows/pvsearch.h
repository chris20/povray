//******************************************************************************
///
/// @file windows/pvsearch.h
///
/// Finds commands and settings by the words that somebody types.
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

#ifndef POVRAY_WINDOWS_PVSEARCH_H
#define POVRAY_WINDOWS_PVSEARCH_H

#include <windows.h>

#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "pvcommands.h"

namespace povwin
{

// Finds commands, pages of the Preferences and single settings by the words that somebody types: by their names, by words
// that mean the same, by the names they had before 3.8, and by where they stand. There is no window here: the Preferences
// have a field for settings and pages, and "Find a Command or Setting" finds commands too.

enum FindKind
{
  fkCommand,                        // an entry of the menu bar
  fkPage,                           // a page of the Preferences
  fkSetting                         // a control on one of them
} ;

struct FindEntry
{
  FindKind              Kind ;
  int                   Id ;                        // of the command; the page (pvprefs.h); of the control (pvprefsdata.h)
  std::string           Name ;
  std::string           Place ;                     // where it stands: "Render > Size and Quality", "Preferences > Rendering"
  double                Weight ;
  std::vector<std::pair<std::string, double>> Fields ; // where it is looked for, in small letters, and what each counts
} ;

typedef std::vector<FindEntry> FindIndex ;

// the commands that a list of the menu bar (CM_LISTRECENT, ...) has now
typedef std::function<std::vector<MenuListCommand> (int List)> FindListFunction ;

void                    FindAddSettings (FindIndex &Index) ;                                    // and their pages
void                    FindAddCommands (FindIndex &Index, const FindListFunction &Entries) ;

// What fits what was typed, the best first: the places in Index, at most Most of them. A word is found at the beginning of
// a word too, and within a longer one with less weight. Nothing for a text without a word.
std::vector<int>        FindIn (const FindIndex &Index, const std::string &Typed, int Most) ;

std::vector<std::string> FindWords (const std::string &Typed) ;                     // without the little ones, such as "the"

// what "Find a Command or Setting" says below the name of a hit: "Command: Render > Size and Quality"
std::string             FindPlaceText (const FindEntry &Entry, bool Possible) ;

// and on its button for the help: "&Look Up "light_source" in the Scene Language Help"
std::string             FindLookUpText (const std::string &Typed) ;

// ---- for the tests -----------------------------------------------------------------------------------------------------

double                  FindHit (const std::string &Text, const std::string &Word) ; // how well a word fits: 0, 0.4, 2, 3

struct OldName
{
  int                   Id ;                        // the command
  const char            *Name ;                     // what it was called in the menus of 3.7 or of an earlier beta of 3.8
} ;

extern const OldName    OldNames [] ;
extern const int        OldNameCount ;

}

#endif
