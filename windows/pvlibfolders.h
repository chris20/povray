//******************************************************************************
///
/// @file windows/pvlibfolders.h
///
/// The folders that an INI file names for include files, pictures and fonts, and changes to the lines that name them.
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

#ifndef POVRAY_WINDOWS_PVLIBFOLDERS_H
#define POVRAY_WINDOWS_PVLIBFOLDERS_H

#include <string>
#include <vector>

// The folders in which scenes find their include files, pictures and fonts, as an INI file names them (Library_Path, or +L for
// short). What a line of such a file means is asked of POV-Ray's own parser, so there is no second set of rules here.

namespace povwin
{

// The folders of an INI file as POV-Ray takes them, in its order: `~/` and variables are replaced, and the folders of files that
// this one includes are among them. Each byte of a name is the one that the file system is asked with. There are none if there
// is no such file; where POV-Ray stops at an error, the list ends.
std::vector<std::string> LibraryFolders (const std::string& IniFile) ;

enum LibraryState
{
  lsPlain,                          // the line can be moved, and it can go
  lsMixed,                          // it sets something else as well
  lsOpenQuote,                      // it has a quotation mark without its second one: lines behind it belong to the name
  lsOtherFile                       // the folder stands in another file, which this line includes
} ;

// a line that names folders
struct LibraryEntry
{
  int                   Line ;                  // its number in the file, from 1
  std::string           Text ;                  // as it stands there: the name without its quotation marks, or several names
  std::vector<std::string> Folders ;            // as POV-Ray takes them
  LibraryState          State ;
  std::string           Other ;                 // lsOtherFile: the name of that file
  std::string           Error ;                 // what POV-Ray says about the line if it stops there; then no render starts
} ;

// The lines of an INI file that name folders, to be shown and changed. A change touches only these lines; everything else stays
// as it is, to the byte.
class LibraryList
{
  public:
    explicit LibraryList (const std::string& Content = std::string ()) ;

    const std::string& Content (void) const { return (m_Content) ; }

    // in the order in which POV-Ray reads them, those behind an error as well
    const std::vector<LibraryEntry>& Entries (void) const { return (m_Entries) ; }

    // the first line at which POV-Ray stops, and what it says about it; 0 if it reads them all
    int ErrorLine (void) const { return (m_ErrorLine) ; }
    const std::string& Error (void) const { return (m_Error) ; }

    int Find (const std::string& Folder) const ;        // the entry that names it, or -1

    // Each of these changes nothing and returns false if there is no such change, or if something else in the file would mean
    // another thing after it.
    bool Add (const std::string& Folder) ;              // behind the last one
    bool Remove (int Entry) ;
    bool Move (int Entry, int Step) ;                   // -1: in front of the one above it, 1: behind the one below it

    int PlaceAfter (int Entry, int Step) const ;        // which entry it is after this move; -1: there is no such move

  private:
    struct TextLine
    {
      std::string       Text ;
      std::string       End ;
    } ;

    static std::vector<TextLine> LinesOf (const std::string& Content) ;
    size_t PlaceForNew (const std::vector<TextLine>& Lines) const ;
    bool Take (const std::vector<TextLine>& Lines, const std::vector<LibraryEntry>& Entries) ;

    std::string         m_Content ;
    std::vector<LibraryEntry> m_Entries ;
    std::vector<std::string> m_Settings ;               // everything else that the file sets
    int                 m_ErrorLine ;
    std::string         m_Error ;
} ;

}

#endif // POVRAY_WINDOWS_PVLIBFOLDERS_H
