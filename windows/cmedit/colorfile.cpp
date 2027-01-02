//******************************************************************************
///
/// @file windows/cmedit/colorfile.cpp
///
/// The colors of the editor in a file of their own (see colorfile.h).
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
#include "settings.h"
#include "colorfile.h"
#include "..\pvcommands.h"
#include "..\pvedit.h"

#include <string>
#include <vector>

extern CodemaxColors    DefaultColours ;
extern CodemaxFontStyles DefaultFontStyles ;

namespace povwin
{

namespace
{

const LONGLONG          LargestFile = 1024 * 1024 ;     // (a pvedit.ini has about 10 KB)
const COLORREF          NoColor = 0x02000000 ;          // a value that no color in a file can have

std::string InQuotes (const std::string &Name)
{
  return ("'" + Name.substr (Name.find_last_of ("\\/") + 1) + "'") ;
}

// the size of a file; -1: it is not there, or not a file
LONGLONG SizeOf (const std::string &Name)
{
  WIN32_FILE_ATTRIBUTE_DATA found ;

  if (!GetFileAttributesEx (Name.c_str (), GetFileExInfoStandard, &found) || (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
    return (-1) ;
  return ((LONGLONG) found.nFileSizeHigh << 32 | found.nFileSizeLow) ;
}

// whether it names one of the editor's colors with a value that can be read
bool HasColors (const std::string &Name)
{
  CEditIni ini (Name.c_str (), "Colours") ;

  for (int i = 0 ; i < ColourCount () ; i++)
    if (ini.HasValue (ColourName (i)) && ColourFromText (ini.ReadString (ColourName (i), ""), NoColor) != NoColor)
      return (true) ;
  return (false) ;
}

// Whether a file holds nothing but colors, so that nothing is lost with it: every line that says something belongs to one of the two sections.
// Notes beside them do not count, but a file that has nothing else is somebody's.
bool OnlyColors (const std::string &Name)
{
  LONGLONG              size = SizeOf (Name) ;
  std::vector<char>     text ;
  std::string           line ;
  bool                  inside = false ;
  bool                  notes = false ;

  if (size <= 0)
    return (size == 0) ;
  FILE *f = size <= LargestFile ? fopen (Name.c_str (), "rb") : NULL ;
  if (f == NULL)
    return (false) ;
  text.resize ((size_t) size) ;
  text.resize (fread (&text [0], 1, text.size (), f)) ;
  fclose (f) ;
  text.push_back ('\n') ;
  if (text.size () > 3 && memcmp (&text [0], "\xEF\xBB\xBF", 3) == 0)
    text.erase (text.begin (), text.begin () + 3) ;     // (the mark that some editors put before a text in UTF-8)
  for (char c : text)
  {
    if (c != '\n' && c != '\r')
    {
      if (c != ' ' && c != '\t')
        line += c ;
      continue ;
    }
    if (!line.empty () && line [0] == '[')
      inside = _stricmp (line.c_str (), "[Colours]") == 0 || _stricmp (line.c_str (), "[Styles]") == 0 ;
    if (!line.empty () && line [0] == ';')
      notes = true ;
    else if (!line.empty () && !inside)
      return (false) ;
    line.clear () ;
  }
  return (inside || !notes) ;
}

}

std::string ReadColorFile (const std::string &Name, CodemaxColors *Colors, CodemaxFontStyles *Styles)
{
  LONGLONG size = SizeOf (Name) ;

  if (size < 0)
    return ("The file " + InQuotes (Name) + " is not there.") ;
  if (size > LargestFile || !HasColors (Name))
    return ("The file " + InQuotes (Name) + " has no colors for the editor in it.") ;
  CEditIni ini (Name.c_str (), "Colours") ;
  ColoursFromIni (&ini, Colors, &DefaultColours) ;
  StylesFromIni (&ini, Styles, &DefaultFontStyles) ;
  return ("") ;
}

std::string WriteColorFile (const std::string &Name, const CodemaxColors &Colors, const CodemaxFontStyles &Styles)
{
  std::string text = "; Colors for the editor of POV-Ray for Windows. To use them: " + CommandPath (CM_PREFSCOLORS) + ", \"Load ...\".\r\n"
                     "; A color is #RRGGBB, or nothing for the one of Windows. A style is normal, bold, italic, bold italic or underline.\r\n" ;
  std::string beside = Name + ".new" ;

  if (SizeOf (Name) > 0 && !OnlyColors (Name))
    return ("The file " + InQuotes (Name) + " is there already and holds something else than colors. Please choose another name.") ;
  text += "\r\n[Colours]\r\n" ;
  for (int i = 0 ; i < ColourCount () ; i++)
    text += std::string (ColourName (i)) + "=" + (LPCSTR) ColourToText (((const COLORREF *) &Colors) [i]) + "\r\n" ;
  text += "\r\n[Styles]\r\n" ;
  for (int i = 0 ; i < FontStyleCount () ; i++)
    text += std::string (FontStyleName (i)) + "=" + (LPCSTR) FontStyleToText (((const BYTE *) &Styles) [i]) + "\r\n" ;

  // (beside it first: with a full disk the older file stays)
  while (GetFileAttributes (beside.c_str ()) != INVALID_FILE_ATTRIBUTES)
    beside += '~' ;
  FILE *f = fopen (beside.c_str (), "wb") ;
  bool done = f != NULL && fwrite (text.data (), 1, text.size (), f) == text.size () ;
  if (f != NULL)
    done = fclose (f) == 0 && done && MoveFileEx (beside.c_str (), Name.c_str (), MOVEFILE_REPLACE_EXISTING) ;
  if (done)
    return ("") ;
  if (f != NULL)
    DeleteFile (beside.c_str ()) ;
  return ("The colors could not be saved in the file " + InQuotes (Name) + ".") ;
}

}
