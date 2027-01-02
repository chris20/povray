//******************************************************************************
///
/// @file windows/pvprefslayout.h
///
/// Where everything stands on a page of the Preferences: worked out from the
/// table of settings, in dialog units.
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

#ifndef POVRAY_WINDOWS_PVPREFSLAYOUT_H
#define POVRAY_WINDOWS_PVPREFSLAYOUT_H

#include <windows.h>

#include <functional>
#include <string>
#include <vector>

#include "pvprefsdata.h"

namespace povwin
{

// A page of the Preferences is made of pieces: each is one control with its place. All places are in dialog units, from the
// top left corner of the page, so that Windows scales them for the monitor. The distances are those of Microsoft's rules
// for dialogs; the fields of a group stand below each other, and a label is level with its field.

enum PrefPieceKind
{
  peTitle,                          // the title of a group, in bold letters
  peSentence,                       // a sentence of the group, or below a control
  peLabel,                          // what stands in front of a field; the letter for Alt in it goes to the next piece
  peCheck,
  peRadio,
  peCombo,
  peEdit,                           // a field for a number; it holds the arrows at its right end
  peArrows,                         // (within the field before them)
  peSlider,
  pePercent,                        // the value of the slider before it
  pePath,                           // a text that can only be read and copied, in a field
  peText,                           // a text that can only be read
  peButton,
  pePlace,                          // one of the nine buttons
  pePart
} ;

struct PrefPiece
{
  PrefPieceKind         Kind ;
  int                   Row ;                       // of the table
  int                   Id ;                        // the number of this control
  int                   Choice ;                    // of a row that is several controls: which one
  std::string           Text ;                      // with the letter for Alt
  int                   X, Y, Width, Height ;
} ;

// Titles and sentences have numbers from this one on, in their order on the page.
const int               PrefTextFirst = 5911 ;
const int               PrefTextLast = 5990 ;

// what the arithmetic has to ask
struct PrefScreen
{
  // The size of a text in dialog units, rounded up. Width 0: in one line, else it goes on in the next line at the end of the width.
  std::function<void (const std::string& Text, bool Bold, int Width, int *Across, int *Down)> Measure ;
  // the size of a part: of its dialog in pvengine.rc
  std::function<void (int Dialog, int *Width, int *Height)> PartSize ;
  // the choices of a list that only the running program knows; empty for the table's
  std::function<std::vector<std::string> (const PrefRow& Row)> Choices ;
  // whether a row has a place now; empty: all have
  std::function<bool (const PrefRow& Row)> Shown ;
} ;

// The pieces of a page that is so wide, in the order in which Tab goes through them. Returns its height.
int PrefLayOut (int Page, int Width, const PrefScreen& Screen, std::vector<PrefPiece>& Pieces) ;

const int               PrefPageWidth = 345 ;       // what every page fits into; the parts are made for it
const int               PrefIndent = 7 ;            // of all that stands below a title

// The size of texts in a font, in the dialog units of the first one. Both fonts must stay as long as this is used.
class PrefFonts
{
public:
  PrefFonts (HFONT Normal, HFONT Bold) ;
  ~PrefFonts () ;
  void Measure (const std::string& Text, bool Bold, int Width, int *Across, int *Down) const ;
  int AcrossToPixels (int Units) const { return (MulDiv (Units, m_BaseX, 4)) ; }
  int DownToPixels (int Units) const { return (MulDiv (Units, m_BaseY, 8)) ; }

private:
  PrefFonts (const PrefFonts&) ;
  PrefFonts& operator= (const PrefFonts&) ;

  HDC                   m_Dc ;
  HFONT                 m_Normal ;
  HFONT                 m_Bold ;
  int                   m_BaseX ;                   // the average width of a letter: 4 dialog units
  int                   m_BaseY ;                   // the height of a line: 8 dialog units
} ;

}

#endif
