//******************************************************************************
///
/// @file windows/pvhitlist.h
///
/// The list below a search field.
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

#ifndef POVRAY_WINDOWS_PVHITLIST_H
#define POVRAY_WINDOWS_PVHITLIST_H

#include <windows.h>

#include <string>
#include <vector>

namespace povwin
{

// The list below a search field, with what was found: the name of each hit, below it where it stands, and at the right its
// key. It is a list box of the resource script (LBS_OWNERDRAWFIXED | LBS_HASSTRINGS) that this class fills and draws. The
// keyboard stays in the field, whose arrow keys choose a hit; one is always chosen, the first one at first.

struct HitLine
{
  std::string           Name ;
  std::string           Place ;
  std::string           Key ;                       // or ""
  bool                  Gray ;                      // it cannot be chosen now
} ;

class HitList
{
public:
  HitList (void) ;

  void Attach (HWND List, HFONT Normal, HFONT Bold, int Dpi) ;  // also for another scale; the fonts stay the caller's
  void Show (const std::vector<HitLine> &Lines) ;
  int Chosen (void) const ;                         // -1: there is none
  int At (LPARAM Point) const ;                     // under the mouse, as a mouse message for the list gives it; -1: none
  bool Moves (UINT Key) ;                           // a key that was pressed in the field: whether it was one for the list
  int LineHeight (void) const ;                     // in pixels
  void Draw (const DRAWITEMSTRUCT *Item) const ;    // for WM_DRAWITEM

private:
  std::vector<HitLine>  m_Lines ;
  HWND                  m_List ;
  HFONT                 m_Normal ;
  HFONT                 m_Bold ;
  int                   m_TextHeight ;
  int                   m_Space ;                   // above, below and beside the texts
} ;

}

#endif
