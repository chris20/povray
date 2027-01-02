//******************************************************************************
///
/// @file windows/pvpermittedlist.h
///
/// The list of the folders that scenes may write into or read from, as the page
/// Scene Permissions of the Preferences shows and changes it.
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

#ifndef POVRAY_WINDOWS_PVPERMITTEDLIST_H
#define POVRAY_WINDOWS_PVPERMITTEDLIST_H

#include <string>
#include <vector>

// The folders that the page Scene Permissions lists are the entries of two sections of pvengine.ini. Into those of [Permitted Output Paths]
// scenes may write, and read there too; in those of [Permitted Input Paths] they may only read. What an entry can say is in pvpermitted.h.
//
// The name of an entry is a number. An entry can begin with a word for one of the program's own folders, which holds for wherever that is.
// What is not changed here keeps its text, with its word and its mark.

namespace povwin
{

// The program reads the entries with the numbers from 0 to this one less 1 (read_permitted_folders in pvmisc.cpp).
const int               PermittedMost = 69 ;

// a word that an entry can begin with, and the folder it stands for
struct PermittedWord
{
  std::string           Word ;
  std::string           Folder ;
} ;

struct PermittedEntry
{
  bool                  Write ;                 // scenes may write there too
  std::string           Text ;                  // as it stands in the file
  std::string           Folder ;                // the folder that is meant, with a backslash at its end; empty: nothing that the program can use
  bool                  WithFolders ;           // the folders in it are meant too
} ;

// One number that has to be written into the file, or that has to go from it if the text is empty.
struct PermittedStep
{
  bool                  Write ;                 // of which section
  int                   Number ;
  std::string           Text ;
} ;

class PermittedList
{
  public:
    // the texts of a section by their numbers; an empty one: there is no entry with this number
    typedef std::vector<std::string> Section ;

    PermittedList (void) {}
    PermittedList (const Section& Write, const Section& Read, const std::vector<PermittedWord>& Words, const std::string& Start = std::string ()) ;

    // First those that scenes may write into, then the others, both in the order of their numbers.
    const std::vector<PermittedEntry>& Entries (void) const { return (m_Entries) ; }

    // The first entry about this folder, whatever it permits. -1: there is none.
    int                 Find (const std::string& Folder) const ;

    // Scenes may write into this folder from now on, and read there, but not in those in it: as when they have asked for it before a render.
    // Gives back where the entry is; -1: there is no room for it, or no folder can have this name.
    int                 Add (const std::string& Folder) ;

    // Permits more or less with an entry. Gives back where it is now; -1: there is no room for it where it has to go, or it means no folder.
    int                 Change (int Entry, bool Write, bool WithFolders) ;

    void                Remove (int Entry) ;

    // What has to be written so that the file says what the list says. The numbers have no gaps then. In whatever step it ends before its end,
    // no entry is lost, and nothing is permitted that is not permitted before or afterwards.
    std::vector<PermittedStep> Steps (void) const ;

  private:
    int                 Room (bool Write) const ;           // where the next one goes in the list, -1 if the section is full

    Section             m_Before [2] ;                      // by PermittedEntry::Write
    std::vector<PermittedEntry> m_Entries ;
} ;

// The folder that an entry means. One that does not say its whole way is meant from the folder Start. Empty: there is none, or its name is
// too long.
std::string PermittedMeaning (const std::string& Text, const std::vector<PermittedWord>& Words, const std::string& Start = std::string ()) ;

// A text as it has to stand in the file, so that it is read as it is: blanks and quotation marks at its ends need a pair of these around it.
std::string PermittedIniText (const std::string& Text) ;

// Whether one of these folders is in it, however deep, or is the folder itself.
bool HoldsOneOf (const std::string& Folder, const std::vector<std::string>& Others) ;

}

#endif // POVRAY_WINDOWS_PVPERMITTEDLIST_H
