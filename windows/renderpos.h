//******************************************************************************
///
/// @file windows/renderpos.h
///
/// Where the render window goes: beside the main window on the monitor the main
/// window is on, or, where it was last left, onto a monitor if it is on none.
/// Plain functions of rectangles, so that they can be checked with made-up
/// monitor layouts.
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

#ifndef POVWIN_RENDERPOS_H
#define POVWIN_RENDERPOS_H

#include <windows.h>

namespace povwin
{

// where the render window goes when a render starts ([RenderWindow] Placement)
enum RenderPlacement
{
  rpBesideAtFirstRender = 0,                        // beside the main window at the first render of the session
  rpBesideAtEveryRender = 1,                        // beside it at every render
  rpWhereLeft = 2                                   // where it was last left
} ;

// which side of the main window ([RenderWindow] PlacementSide)
enum RenderSide
{
  rsMostRoom = 0,                                   // the side with more free width; equal: the right
  rsLeft = 1,
  rsRight = 2
} ;

// whether an attached render window follows the main window ([RenderWindow] Follow)
enum RenderFollow
{
  rfWhileMoving = 0,                                // while the main window is moved or sized
  rfAfterMoving = 1,                                // when the move or size ends
  rfNever = 2
} ;

// the gap and the shift ([RenderWindow] PlacementGap, PlacementShift): pixels of the screen as typed, not scaled
const int RenderOffsetMin = -200 ;
const int RenderOffsetMax = 200 ;

struct RenderMonitor
{
  RECT        Monitor ;                             // the whole monitor
  RECT        Work ;                                // without the taskbar and docked bars
} ;

inline int OverlapArea (const RECT &a, const RECT &b)
{
  int w = (a.right < b.right ? a.right : b.right) - (a.left > b.left ? a.left : b.left) ;
  int h = (a.bottom < b.bottom ? a.bottom : b.bottom) - (a.top > b.top ? a.top : b.top) ;
  return (w > 0 && h > 0 ? w * h : 0) ;
}

// the distance between two rectangles (0 when they touch or overlap), squared
inline long long GapSquared (const RECT &a, const RECT &b)
{
  long long dx = a.right < b.left ? b.left - a.right : b.right < a.left ? a.left - b.right : 0 ;
  long long dy = a.bottom < b.top ? b.top - a.bottom : b.bottom < a.top ? a.top - b.bottom : 0 ;
  return (dx * dx + dy * dy) ;
}

// the monitor a rectangle is on, as Windows decides it (MONITOR_DEFAULTTONEAREST): the one it overlaps most, else the
// nearest; -1 if there are none
inline int MonitorOf (const RECT &r, const RenderMonitor *monitors, int count)
{
  int         best = -1 ;
  int         bestArea = 0 ;
  long long   bestGap = 0 ;

  for (int i = 0 ; i < count ; i++)
  {
    int area = OverlapArea (r, monitors [i].Monitor) ;
    if (area > bestArea)
    {
      best = i ;
      bestArea = area ;
    }
  }
  if (best >= 0)
    return (best) ;
  for (int i = 0 ; i < count ; i++)
  {
    long long gap = GapSquared (r, monitors [i].Monitor) ;
    if (best < 0 || gap < bestGap)
    {
      best = i ;
      bestGap = gap ;
    }
  }
  return (best) ;
}

// The visible frame of a render window Width x Height (visible frame sizes) beside the main window's visible frame
// Main, on the monitor the main window is on: on the side asked for (rsMostRoom: the side with more free width in that
// monitor's work area, the right when equal), Gap pixels from the main window's edge (0: touching, negative:
// overlapping), its top Shift pixels below the main window's top, then moved to lie wholly in the work area. When it
// does not fit there it goes to that edge of the work area, over the main window. Returns false, with nothing placed,
// when it is larger than the work area or there is no monitor: the caller then does what it did before.
inline bool PlaceBeside (const RECT &main, int width, int height, int side, int gap, int shift,
                         const RenderMonitor *monitors, int count, POINT *topLeft, bool *onRight = NULL)
{
  int m = MonitorOf (main, monitors, count) ;
  if (m < 0 || topLeft == NULL)
    return (false) ;
  const RECT &work = monitors [m].Work ;
  if (width > work.right - work.left || height > work.bottom - work.top)
    return (false) ;
  int roomLeft = main.left - work.left ;
  int roomRight = work.right - main.right ;
  bool right = side == rsRight || (side == rsMostRoom && roomRight >= roomLeft) ;
  int x = right ? main.right + gap : main.left - width - gap ;
  if (x + width > work.right)
    x = work.right - width ;
  if (x < work.left)
    x = work.left ;
  int y = main.top + shift ;
  if (y + height > work.bottom)
    y = work.bottom - height ;
  if (y < work.top)
    y = work.top ;
  topLeft->x = x ;
  topLeft->y = y ;
  if (onRight != NULL)
    *onRight = right ;
  return (true) ;
}

// Whether a render window Width wide fits wholly in the work area on one side of the main window, Gap from it (the
// work area of the monitor the main window is on). An attached window that no longer does when a move of the main
// window ends is placed again by the normal rule.
inline bool FitsBeside (const RECT &main, int width, bool right, int gap, const RenderMonitor *monitors, int count)
{
  int m = MonitorOf (main, monitors, count) ;
  if (m < 0)
    return (false) ;
  const RECT &work = monitors [m].Work ;
  int x = right ? main.right + gap : main.left - width - gap ;
  return (x >= work.left && x + width <= work.right) ;
}

// The largest that a new render window may be on this monitor, with its frame, of which Hidden is not drawn on each side: 64 pixels
// less than the monitor across and 48 less down, and what is drawn no larger than the work area (at a scale of more than 100% the
// taskbar is higher than those 48 pixels).
inline SIZE LargestNewWindow (const RenderMonitor &monitor, const RECT &hidden)
{
  const int   width = monitor.Work.right - monitor.Work.left + hidden.left + hidden.right ;
  const int   height = monitor.Work.bottom - monitor.Work.top + hidden.top + hidden.bottom ;
  SIZE        largest = { monitor.Monitor.right - monitor.Monitor.left - 64, monitor.Monitor.bottom - monitor.Monitor.top - 48 } ;

  if (largest.cx > width)
    largest.cx = width ;
  if (largest.cy > height)
    largest.cy = height ;
  return (largest) ;
}

// from First to Last moved to where it is between From and To, and made as long as that if it is longer
inline void IntoRange (LONG *first, LONG *last, LONG from, LONG to)
{
  const LONG  length = (*last - *first < to - from ? *last - *first : to - from) ;

  if (*first > to - length)
    *first = to - length ;
  if (*first < from)
    *first = from ;
  *last = *first + length ;
}

// whether a monitor shows any of this outside its taskbar and docked bars
inline bool SeenOnAny (int left, int top, int right, int bottom, const RenderMonitor *monitors, int count)
{
  const RECT  r = { left, top, right, bottom } ;

  for (int i = 0 ; i < count ; i++)
    if (OverlapArea (r, monitors [i].Work) > 0)
      return (true) ;
  return (false) ;
}

// A window rectangle Where, of whose frame Hidden is not drawn on each side, moved so that every edge of what is drawn is seen. One
// that is not, behind the taskbar or where there is no monitor, brings the window into the work area of its monitor in that
// direction, and makes it as large as that if it is larger. An edge that is seen in part, as with a window on two monitors,
// changes nothing. Returns whether the rectangle changed.
inline bool ShowEdges (RECT *where, const RECT &hidden, const RenderMonitor *monitors, int count)
{
  if (where == NULL || count <= 0)
    return (false) ;
  const RECT  r = { where->left + hidden.left, where->top + hidden.top, where->right - hidden.right, where->bottom - hidden.bottom } ;
  const RECT  &work = monitors [MonitorOf (r, monitors, count)].Work ;
  RECT        seen = r ;

  if (!SeenOnAny (r.left, r.top, r.left + 1, r.bottom, monitors, count) || !SeenOnAny (r.right - 1, r.top, r.right, r.bottom, monitors, count))
    IntoRange (&seen.left, &seen.right, work.left, work.right) ;
  if (!SeenOnAny (r.left, r.top, r.right, r.top + 1, monitors, count) || !SeenOnAny (r.left, r.bottom - 1, r.right, r.bottom, monitors, count))
    IntoRange (&seen.top, &seen.bottom, work.top, work.bottom) ;
  SetRect (where, seen.left - hidden.left, seen.top - hidden.top, seen.right + hidden.right, seen.bottom + hidden.bottom) ;
  return (!EqualRect (&seen, &r)) ;
}

// A window rectangle Where that no monitor shows any of (the bounding rectangle of all monitors can hold space that none
// covers) moved into the work area of the monitor nearest to it; anything else stays as it is. Returns whether it moved.
inline bool OntoAMonitor (RECT *where, const RenderMonitor *monitors, int count)
{
  if (where == NULL || count <= 0)
    return (false) ;
  for (int i = 0 ; i < count ; i++)
    if (OverlapArea (*where, monitors [i].Monitor) > 0)
      return (false) ;
  int m = MonitorOf (*where, monitors, count) ;
  const RECT &work = monitors [m].Work ;
  int width = where->right - where->left ;
  int height = where->bottom - where->top ;
  int x = where->left ;
  int y = where->top ;
  if (x + width > work.right)
    x = work.right - width ;
  if (x < work.left)
    x = work.left ;
  if (y + height > work.bottom)
    y = work.bottom - height ;
  if (y < work.top)
    y = work.top ;
  where->left = x ;
  where->top = y ;
  where->right = x + width ;
  where->bottom = y + height ;
  return (true) ;
}

}

#endif // POVWIN_RENDERPOS_H
