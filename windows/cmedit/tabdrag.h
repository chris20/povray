//******************************************************************************
///
/// @file windows/cmedit/tabdrag.h
///
/// The editor's tab order: the pure reorder model, and dragging a file tab to
/// a new place with the mouse.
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

#ifndef __TABDRAG_H__
#define __TABDRAG_H__

#include <windows.h>
#include <algorithm>

//------------------------------------------------------------------------------------------------------------------------
// The tab model. Count tabs; the first Fixed of them (the Messages tab) never move and are not drop targets. A move
// takes the tab at From out and puts it back so that it ends at index To; the tabs between shift by one. Everything the
// editor keys by tab position (the editor list, the tab items) is moved with this one function.

inline bool TabMoveValid (int Count, int Fixed, int From, int To)
{
  return (Fixed >= 0 && From >= Fixed && To >= Fixed && From < Count && To < Count && From != To) ;
}

template <class T> bool TabModelMove (T *Items, int Count, int Fixed, int From, int To)
{
  if (Items == NULL || !TabMoveValid (Count, Fixed, From, To))
    return (false) ;
  if (From < To)
    std::rotate (Items + From, Items + From + 1, Items + To + 1) ;
  else
    std::rotate (Items + To, Items + From, Items + From + 1) ;
  return (true) ;
}

// Takes the editor at Index out of the list of Count editors. Each editor holds its own place in the list (m_Index), so
// those that move up get their numbers again.
template <class T> bool EditorListRemove (T **Editors, int &Count, int Index)
{
  if (Editors == NULL || Index < 0 || Index >= Count)
    return (false) ;
  std::copy (Editors + Index + 1, Editors + Count, Editors + Index) ;
  Count-- ;
  for (int i = Index ; i < Count ; i++)
    Editors [i]->m_Index = i ;
  return (true) ;
}

//------------------------------------------------------------------------------------------------------------------------
// Dragging (tabdrag.cpp). TabWndProc calls TabDragTrack on WM_LBUTTONDOWN over a file tab, instead of passing the press
// to the tab control. It returns when the button is released, Escape is pressed, the right button is pressed or the
// capture is lost. A press that never moves past the drag distance is a plain click: the control then gets the press
// (Down*) and the release, and selects the tab. After a drag the dragged tab is selected. Fixed: the number of fixed
// tabs (1, the Messages tab).

bool TabDragTrack (HWND Tab, int FromTab, POINT Start, int Fixed, WPARAM DownWParam, LPARAM DownLParam) ;   // true if moved
bool TabDragActive (void) ;
void TabDragCaptureChanged (HWND NewCapture) ;                        // TabWndProc: WM_CAPTURECHANGED
int  TabDropTargetAt (HWND Tab, POINT Client, int Fixed) ;            // tab index under (or nearest in the row), -1 if none
bool TabScrollBy (HWND Tab, int Direction) ;                          // one-row (single-line) control: scroll one tab

// the last drag, for tests and their logs
typedef struct
{
  int         From ;
  int         To ;              // -1: no move
  bool        Dragged ;         // went past the drag distance
  bool        Cancelled ;       // Escape, right button or lost capture
  int         Scrolls ;         // edge scrolls done while dragging
} TabDragResult ;

extern TabDragResult LastTabDrag ;

#endif
