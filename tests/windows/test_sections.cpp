//******************************************************************************
///
/// @file tests/windows/test_sections.cpp
///
/// Tests of the names of INI sections in a list.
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

#include "pvsections.h"

#include <algorithm>
#include <string>

#include "check.h"

// The rule (pvsections.h): the text of the chosen entry goes into a buffer of a given size, and never past its end. The names
// come from an INI file, which can be somebody else's.

using namespace povwin ;

namespace
{

struct Names
{
    HWND                List ;

    // (no style that shows it: the list of the toolbar without a toolbar)
    Names () : List (CreateWindow ("ComboBox", "", CBS_DROPDOWNLIST, 0, 0, 200, 200, NULL, NULL, GetModuleHandle (NULL), NULL)) {}
    ~Names () { DestroyWindow (List) ; }

    void Add (const std::string& Name) { SendMessage (List, CB_ADDSTRING, 0, (LPARAM) Name.c_str ()) ; }
    void Choose (int Index) { SendMessage (List, CB_SETCURSEL, Index, 0) ; }
} ;

// as the variables of a program stand behind each other
struct Memory
{
    char                Name [64] ;
    char                Behind [512] ;

    Memory () { std::fill_n (Name, sizeof (*this), 'x') ; }
    bool Untouched () const { return (std::count (Behind, Behind + sizeof (Behind), 'x') == sizeof (Behind)) ; }
} ;

std::string Section (size_t Size)
{
  return ("[" + std::string (Size - 2, 'n') + "]") ;
}

}

TEST_GROUP (ChosenTextFits)
{
  Names                 names ;

  names.Add ("[320x240, No AA]") ;
  for (size_t size : { 63, 64, 65, 200, 255 })
    names.Add (Section (size)) ;

  {
    Memory              m ;
    names.Choose (0) ;
    CHECK (ChosenText (names.List, m.Name, sizeof (m.Name))) ;
    CHECK_EQ (std::string (m.Name), std::string ("[320x240, No AA]")) ;
    CHECK (m.Untouched ()) ;
  }

  // the longest that fits, and the ones that do not: as much of them as there is room for
  for (int i = 1 ; i <= 5 ; i++)
  {
    Memory              m ;
    const std::string   whole = Section (i == 1 ? 63 : i == 2 ? 64 : i == 3 ? 65 : i == 4 ? 200 : 255) ;

    names.Choose (i) ;
    CHECK (ChosenText (names.List, m.Name, sizeof (m.Name))) ;
    CHECK (m.Untouched ()) ;
    m.Name [sizeof (m.Name) - 1] = '\0' ;                   // (so that a failure above does not run on)
    CHECK_EQ (std::string (m.Name), whole.substr (0, sizeof (m.Name) - 1)) ;
  }

  // the size that the program uses holds the longest name there can be
  {
    char                name [SectionNameSize] ;
    names.Choose (5) ;
    CHECK (ChosenText (names.List, name, sizeof (name))) ;
    CHECK_EQ (std::string (name), Section (SectionNameSize - 1)) ;
  }
}

TEST_GROUP (ChosenTextOfNothing)
{
  Names                 names ;
  char                  name [64] = "[as it was]" ;

  // an INI file without sections, and a list in which nothing is chosen
  CHECK (!ChosenText (names.List, name, sizeof (name))) ;
  CHECK_EQ (std::string (name), std::string ("[as it was]")) ;
  names.Add ("[320x240, No AA]") ;
  names.Choose (-1) ;
  CHECK (!ChosenText (names.List, name, sizeof (name))) ;
  CHECK_EQ (std::string (name), std::string ("[as it was]")) ;
}
