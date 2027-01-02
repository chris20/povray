//******************************************************************************
///
/// @file windows/pvhitlist.cpp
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

#define POVWIN_FILE

#include <windows.h>

#include <algorithm>
#include <string>
#include <vector>

#include "pvdpi.h"
#include "pvhitlist.h"

// this must be the last file included
#include "syspovdebug.h"

namespace povwin
{

HitList::HitList (void) : m_List (NULL), m_Normal (NULL), m_Bold (NULL), m_TextHeight (0), m_Space (0)
{
}

void HitList::Attach (HWND List, HFONT Normal, HFONT Bold, int Dpi)
{
  HDC                   dc = GetDC (List) ;
  HGDIOBJ               before = SelectObject (dc, Bold) ;
  TEXTMETRIC            bold, normal ;

  GetTextMetrics (dc, &bold) ;
  SelectObject (dc, Normal) ;
  GetTextMetrics (dc, &normal) ;
  SelectObject (dc, before) ;
  ReleaseDC (List, dc) ;
  m_List = List ;
  m_Normal = Normal ;
  m_Bold = Bold ;
  m_TextHeight = std::max (bold.tmHeight, normal.tmHeight) ;
  m_Space = ScaleForDpi (4, Dpi) ;
  SendMessage (List, LB_SETITEMHEIGHT, 0, LineHeight ()) ;
}

int HitList::LineHeight (void) const
{
  return (2 * m_TextHeight + 2 * m_Space) ;
}

void HitList::Show (const std::vector<HitLine> &Lines)
{
  m_Lines = Lines ;
  SendMessage (m_List, WM_SETREDRAW, FALSE, 0) ;
  SendMessage (m_List, LB_RESETCONTENT, 0, 0) ;
  // the text of a line is what a screen reader says
  for (const HitLine &line : m_Lines)
    SendMessage (m_List, LB_ADDSTRING, 0, (LPARAM) (line.Name + ", " + line.Place + (line.Key.empty () ? "" : ", ") + line.Key).c_str ()) ;
  SendMessage (m_List, LB_SETCURSEL, m_Lines.empty () ? -1 : 0, 0) ;
  SendMessage (m_List, WM_SETREDRAW, TRUE, 0) ;
  InvalidateRect (m_List, NULL, TRUE) ;
}

int HitList::Chosen (void) const
{
  int chosen = (int) SendMessage (m_List, LB_GETCURSEL, 0, 0) ;

  return (chosen >= 0 && chosen < (int) m_Lines.size () ? chosen : -1) ;
}

int HitList::At (LPARAM Point) const
{
  DWORD at = (DWORD) SendMessage (m_List, LB_ITEMFROMPOINT, 0, Point) ;

  return (HIWORD (at) == 0 && LOWORD (at) < m_Lines.size () ? (int) LOWORD (at) : -1) ;
}

bool HitList::Moves (UINT Key)
{
  RECT                  inside ;
  int                   count = (int) m_Lines.size () ;
  int                   chosen = Chosen () ;

  GetClientRect (m_List, &inside) ;
  int page = std::max (1, (int) inside.bottom / std::max (1, LineHeight ()) - 1) ;
  switch (Key)
  {
    case VK_UP :    chosen-- ; break ;
    case VK_DOWN :  chosen++ ; break ;
    case VK_PRIOR : chosen -= page ; break ;
    case VK_NEXT :  chosen += page ; break ;
    default :       return (false) ;
  }
  if (count > 0)
    SendMessage (m_List, LB_SETCURSEL, std::max (0, std::min (chosen, count - 1)), 0) ;
  return (true) ;
}

void HitList::Draw (const DRAWITEMSTRUCT *Item) const
{
  RECT                  r = Item->rcItem ;
  HDC                   dc = Item->hDC ;
  bool                  selected = (Item->itemState & ODS_SELECTED) != 0 ;
  int                   saved = SaveDC (dc) ;

  FillRect (dc, &r, GetSysColorBrush (selected ? COLOR_HIGHLIGHT : COLOR_WINDOW)) ;
  if (Item->itemID < m_Lines.size ())
  {
    const HitLine &line = m_Lines [Item->itemID] ;
    RECT name = { r.left + m_Space, r.top + m_Space, r.right - m_Space, r.top + m_Space + m_TextHeight } ;
    RECT place = { name.left, name.bottom, name.right, name.bottom + m_TextHeight } ;
    RECT key = name ;
    SetBkMode (dc, TRANSPARENT) ;
    SelectObject (dc, m_Normal) ;
    SetTextColor (dc, GetSysColor (selected ? COLOR_HIGHLIGHTTEXT : COLOR_GRAYTEXT)) ;
    DrawText (dc, line.Place.c_str (), -1, &place, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS) ;
    if (!line.Gray)
      SetTextColor (dc, GetSysColor (selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT)) ;
    if (!line.Key.empty ())
    {
      DrawText (dc, line.Key.c_str (), -1, &key, DT_RIGHT | DT_SINGLELINE | DT_NOPREFIX) ;
      DrawText (dc, line.Key.c_str (), -1, &key, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT) ;
      name.right -= key.right - key.left + 3 * m_Space ;
    }
    SelectObject (dc, m_Bold) ;
    DrawText (dc, line.Name.c_str (), -1, &name, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS) ;
  }
  RestoreDC (dc, saved) ;
  if ((Item->itemState & ODS_FOCUS) != 0 && (Item->itemState & ODS_NOFOCUSRECT) == 0)
    DrawFocusRect (dc, &r) ;
}

}
