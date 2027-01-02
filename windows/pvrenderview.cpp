//******************************************************************************
///
/// @file windows/pvrenderview.cpp
///
/// Where the picture is in the render window, and where the window goes when
/// the zoom changes: what needs no window (see pvrenderview.h).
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

#include "pvrenderview.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace povwin
{

// ---- the bitmap that the window draws ---------------------------------------------------------------------------------

unsigned long long BitmapRowBytes (unsigned Width, int BitsPerPixel)
{
  return (((unsigned long long) Width * BitsPerPixel + 31) / 32 * 4) ;
}

bool BitmapCanBeDrawn (unsigned Width, unsigned Height, int BitsPerPixel)
{
  // (divided, because the product of the largest sides does not fit into 64 bits)
  return (Width > 0 && Height > 0 && BitmapRowBytes (Width, BitsPerPixel) <= 0x7fffffffull / Height) ;
}

// ---- the picture in the window ----------------------------------------------------------------------------------------

// The functions below work on one side of the picture, across or down: it has Size pixels and is shown Shown pixels long.
// Position counts the screen's pixels from the first that shows the picture. (64 bits: a picture of 16,384 pixels at 16
// times its size makes products beyond 32.)

// the pixel of the picture under the center of a screen pixel
static int PixelUnder (int Position, unsigned Size, int Shown)
{
  return ((int) ((2 * (long long) Position + 1) * Size / (2 * (long long) Shown))) ;
}

// The first and the last pixel of the picture that the screen's pixels from First to Last stand for. Where the picture is
// smaller than life, these are all pixels whose centers lie there, not only those that happen to be shown.
static void PixelsUnder (int First, int Last, unsigned Size, int Shown, LONG *From, LONG *To)
{
  if (Shown >= (int) Size)
  {
    *From = PixelUnder (First, Size, Shown) ;
    *To = PixelUnder (Last, Size, Shown) ;
    return ;
  }
  *From = (LONG) ((2 * (long long) First * Size + Shown - 1) / (2 * (long long) Shown)) ;
  *To = (LONG) ((2 * ((long long) Last + 1) * Size + Shown - 1) / (2 * (long long) Shown)) - 1 ;
}

// the screen's pixels that the pixels First to Last of the picture may show in, rounded outward; with a pixel to spare on
// both sides, unless each of them is exactly one pixel of the screen
static void ScreenUnder (unsigned First, unsigned Last, unsigned Size, int Edge, int Shown, LONG *From, LONG *To)
{
  const int             margin = Shown == (int) Size ? 0 : 1 ;

  *From = Edge + (LONG) ((long long) First * Shown / Size) - margin ;
  *To = Edge + (LONG) ((((long long) Last + 1) * Shown + Size - 1) / Size) + margin ;
}

RenderView MaximizedView (unsigned Width, unsigned Height, int ClientWidth, int ClientHeight)
{
  RenderView            view ;
  const long long       width = std::max (Width, 1u) ;
  const long long       height = std::max (Height, 1u) ;

  ClientWidth = std::max (ClientWidth, 1) ;
  ClientHeight = std::max (ClientHeight, 1) ;
  if (width * ClientHeight >= ClientWidth * height)
  {
    view.Width = ClientWidth ;
    view.Height = (int) std::max (ClientWidth * height / width, 1ll) ;
  }
  else
  {
    view.Width = (int) std::max (ClientHeight * width / height, 1ll) ;
    view.Height = ClientHeight ;
  }
  view.Left = (ClientWidth - view.Width) / 2 ;
  view.Top = (ClientHeight - view.Height) / 2 ;
  return (view) ;
}

RenderView ScrolledView (int ShownWidth, int ShownHeight, int XOffset, int YOffset)
{
  const RenderView      view = { -XOffset, -YOffset, std::max (ShownWidth, 1), std::max (ShownHeight, 1) } ;

  return (view) ;
}

bool ViewPixel (const RenderView& View, unsigned Width, unsigned Height, POINT At, POINT *Pixel)
{
  const int             x = std::max (0, std::min ((int) At.x - View.Left, View.Width - 1)) ;
  const int             y = std::max (0, std::min ((int) At.y - View.Top, View.Height - 1)) ;

  Pixel->x = PixelUnder (x, Width, View.Width) ;
  Pixel->y = PixelUnder (y, Height, View.Height) ;
  return (x == At.x - View.Left && y == At.y - View.Top) ;
}

RECT ViewBlock (const RenderView& View, unsigned Width, unsigned Height, unsigned x1, unsigned y1, unsigned x2, unsigned y2)
{
  RECT                  rect ;

  ScreenUnder (x1, x2, std::max (Width, 1u), View.Left, View.Width, &rect.left, &rect.right) ;
  ScreenUnder (y1, y2, std::max (Height, 1u), View.Top, View.Height, &rect.top, &rect.bottom) ;
  return (rect) ;
}

POINT ViewPoint (const RenderView& View, const RECT& Client, POINT At)
{
  POINT                 p ;

  p.x = std::max (std::max ((LONG) View.Left, Client.left), std::min (At.x, std::min ((LONG) (View.Left + View.Width), Client.right) - 1)) ;
  p.y = std::max (std::max ((LONG) View.Top, Client.top), std::min (At.y, std::min ((LONG) (View.Top + View.Height), Client.bottom) - 1)) ;
  return (p) ;
}

bool IsSelection (POINT From, POINT To)
{
  return (abs (To.x - From.x) > 2 && abs (To.y - From.y) > 2) ;
}

RECT ViewSelection (const RenderView& View, unsigned Width, unsigned Height, POINT From, POINT To)
{
  RECT                  pixels ;

  PixelsUnder (std::min (From.x, To.x) - View.Left, std::max (From.x, To.x) - View.Left, Width, View.Width, &pixels.left, &pixels.right) ;
  PixelsUnder (std::min (From.y, To.y) - View.Top, std::max (From.y, To.y) - View.Top, Height, View.Height, &pixels.top, &pixels.bottom) ;
  return (pixels) ;
}

// where an area begins and ends in one direction, as a part of the picture
static double AreaBegin (LONG First, unsigned Size)
{
  return (First == 0 ? 0.0 : (First + 0.5) / Size) ;
}

static double AreaEnd (LONG Last, unsigned Size)
{
  return (std::min (1.0, (Last + 1.5) / Size)) ;
}

std::string RegionOptions (const RECT& Pixels, unsigned Width, unsigned Height)
{
  char                  str [128] ;

  sprintf (str,
           " +sc%f +sr%f +ec%f +er%f",
           AreaBegin (Pixels.left, Width),
           AreaBegin (Pixels.top, Height),
           AreaEnd (Pixels.right, Width),
           AreaEnd (Pixels.bottom, Height)) ;
  return (str) ;
}

// ---- the zoom ---------------------------------------------------------------------------------------------------------

static const double     ZoomSteps [] =
{
  1.0 / 16, 1.0 / 12, 1.0 / 8, 1.0 / 6, 1.0 / 4, 1.0 / 3, 1.0 / 2, 2.0 / 3, 1.0, 1.5, 2.0, 3.0, 4.0, 6.0, 8.0, 12.0, 16.0
} ;

double NextZoom (double Zoom, bool In)
{
  const int             count = sizeof (ZoomSteps) / sizeof (ZoomSteps [0]) ;

  // (a step counts as reached from a hair beside it)
  if (In)
  {
    for (int i = 0 ; i < count ; i++)
      if (ZoomSteps [i] > Zoom * 1.0001)
        return (ZoomSteps [i]) ;
  }
  else
  {
    for (int i = count - 1 ; i >= 0 ; i--)
      if (ZoomSteps [i] < Zoom * 0.9999)
        return (ZoomSteps [i]) ;
  }
  return (Zoom) ;
}

double FitZoom (unsigned Width, unsigned Height, int AvailableWidth, int AvailableHeight)
{
  double                x = (double) std::max (AvailableWidth, 1) / std::max (Width, 1u) ;
  double                y = (double) std::max (AvailableHeight, 1) / std::max (Height, 1u) ;

  return (std::min (1.0, std::min (x, y))) ;
}

double RealTimeZoom (unsigned Width, unsigned Height, const RECT& Frame, const SIZE& Largest, int Percent)
{
  const int             last = sizeof (ZoomSteps) / sizeof (ZoomSteps [0]) - 1 ;

  if (Percent > 0)
    return (std::max (ZoomSteps [0], std::min (Percent / 100.0, ZoomSteps [last]))) ;
  // (not in int, which doesn't hold twice the largest width that a picture can have)
  const bool            small = 2.0 * Width + Frame.left + Frame.right <= Largest.cx / 2 && 2.0 * Height + Frame.top + Frame.bottom <= Largest.cy / 2 ;
  return (small ? 2.0 : 1.0) ;
}

int ZoomedSize (unsigned Size, double Zoom)
{
  return (std::max (1, (int) floor (Size * Zoom + 0.5))) ;
}

std::string ZoomTitle (const std::string& Caption, double Zoom)
{
  char                  str [40] ;

  if (Zoom == 1.0)
    return (Caption) ;
  sprintf_s (str, " - shown at %.0f%%", Zoom * 100.0) ;
  return (Caption + str) ;
}

static int Round (double Value)
{
  return ((int) floor (Value + 0.5)) ;
}

template <typename T> static T Within (T Low, T Value, T High)
{
  return (std::max (Low, std::min (Value, High))) ;
}

RenderPart WholePart (unsigned Width, unsigned Height)
{
  const RenderPart      part = { 0, 0, (double) Width, (double) Height } ;

  return (part) ;
}

RenderPart PartShown (unsigned Width, unsigned Height, double Zoom, int XOffset, int YOffset, int ClientWidth, int ClientHeight)
{
  RenderPart            part = WholePart (Width, Height) ;
  const int             width = ZoomedSize (Width, Zoom) ;
  const int             height = ZoomedSize (Height, Zoom) ;

  if (ClientWidth < width)
  {
    part.X = (double) XOffset * Width / width ;
    part.Width = (double) std::max (ClientWidth, 1) * Width / width ;
  }
  if (ClientHeight < height)
  {
    part.Y = (double) YOffset * Height / height ;
    part.Height = (double) std::max (ClientHeight, 1) * Height / height ;
  }
  return (part) ;
}

RenderPart PartScrolled (const RenderPart& Part, unsigned Width, unsigned Height, double Zoom, int dx, int dy)
{
  RenderPart            part = Part ;

  part.X = Within (0.0, Part.X + (double) dx * Width / ZoomedSize (Width, Zoom), Width - Part.Width) ;
  part.Y = Within (0.0, Part.Y + (double) dy * Height / ZoomedSize (Height, Zoom), Height - Part.Height) ;
  return (part) ;
}

void BarsNeeded (int Width, int Height, int ShownWidth, int ShownHeight, const RenderRoom& Room, bool *Across, bool *Down)
{
  if (*Across && *Down && ShownWidth > Width - Room.BarWidth && ShownHeight > Height - Room.BarHeight)
    return ;
  *Across = ShownWidth > Width ;
  *Down = ShownHeight > Height - (*Across ? Room.BarHeight : 0) ;
  *Across = ShownWidth > Width - (*Down ? Room.BarWidth : 0) ;
}

SIZE OpeningSize (int ShownWidth, int ShownHeight, const RenderRoom& Room, const SIZE& Largest)
{
  const LONG            frameWidth = Room.Frame.left + Room.Frame.right ;
  const LONG            frameHeight = Room.Frame.top + Room.Frame.bottom ;
  bool                  across = false ;
  bool                  down = false ;
  SIZE                  size ;

  BarsNeeded (Largest.cx - frameWidth, Largest.cy - frameHeight, ShownWidth, ShownHeight, Room, &across, &down) ;
  size.cx = std::min (ShownWidth + frameWidth + (down ? Room.BarWidth : 0), Largest.cx) ;
  size.cy = std::min (ShownHeight + frameHeight + (across ? Room.BarHeight : 0), Largest.cy) ;
  return (size) ;
}

// one direction of the window's place, across or down
struct PlaceSide
{
  int                   From ;                      // where the client area begins on the screen
  int                   Size ;                      // its size
  int                   Offset ;                    // how far the picture is scrolled
  bool                  Cut ;                       // there is more of the picture than it shows: a scroll bar
} ;

// Low and High: the room on the screen for the client area; Least: the smallest that Windows makes it
static PlaceSide SideZoomed (unsigned Size, double PartFrom, double PartSize, double Zoom, bool Pointer, int Screen, double Point, int Low, int High, int Least)
{
  // (each product is divided by itself, never multiplied with a rounded quotient: a point on the edge of two pixels stays there)
  const int             shown = ZoomedSize (Size, Zoom) ;
  const int             part = Within (1, Round (PartSize * shown / Size), shown) ;
  const int             from = Within (0, Round (PartFrom * shown / Size), shown - part) ;
  PlaceSide             side ;

  Least = std::max (Least, 1) ;
  if (Pointer)
  {
    // the pixel of the screen that the point falls into, from the picture's edge; where the picture is at least as large as life,
    // one that shows the point's own pixel, not its neighbor
    int at = Within (0, (int) (Point * shown / Size), shown - 1) ;
    if (shown >= (int) Size)
      at += ((int) Point > PixelUnder (at, Size, shown)) - ((int) Point < PixelUnder (at, Size, shown)) ;
    const int edge = Screen - at ;                  // where the picture lies on the screen with that pixel under the pointer

    side.From = std::max (edge + from, Low) ;
    side.Size = std::min (edge + from + part, High) - side.From ;
    if (side.Size < Least)
    {
      side.Size = Least ;
      side.From = std::max (edge, std::min (side.From, edge + shown - Least)) ;
      side.From = std::max (Low, std::min (side.From, High - Least)) ;
    }
    side.Offset = Within (0, side.From - edge, std::max (0, shown - side.Size)) ;
  }
  else
  {
    side.Size = std::max (Least, std::min (part, High - Low)) ;
    side.From = std::max (Low, std::min (Screen, High - side.Size)) ;
    if (side.Size <= part)
      side.Offset = Within (from, Round (Point * shown / Size - side.Size / 2.0), from + part - side.Size) ;
    else
      side.Offset = Within (0, from, std::max (0, shown - side.Size)) ;
  }
  side.Cut = side.Size < shown ;
  return (side) ;
}

RenderPlace PlaceZoomed (unsigned Width, unsigned Height, const RenderPart& Part, double Zoom, const ZoomPoint& Point, const RenderRoom& Room)
{
  const RECT&           frame = Room.Frame ;
  // (without a pointer the corner that stays is that of the client area)
  const int             x = Point.Screen.x + (Point.Pointer ? 0 : frame.left) ;
  const int             y = Point.Screen.y + (Point.Pointer ? 0 : frame.top) ;
  PlaceSide             across ;
  PlaceSide             down ;
  int                   barWidth = 0 ;
  int                   barHeight = 0 ;
  RenderPlace           place ;

  // A scroll bar takes room, and the other direction may then need one too. With less room nothing fits that did not before: a
  // third time finds nothing new.
  for (int i = 0 ; i < 3 ; i++)
  {
    across = SideZoomed (Width, Part.X, Part.Width, Zoom, Point.Pointer, x, Point.X,
                         Room.Work.left + frame.left, Room.Work.right - frame.right - barWidth, Room.MinWidth - frame.left - frame.right - barWidth) ;
    down = SideZoomed (Height, Part.Y, Part.Height, Zoom, Point.Pointer, y, Point.Y,
                       Room.Work.top + frame.top, Room.Work.bottom - frame.bottom - barHeight, Room.MinHeight - frame.top - frame.bottom - barHeight) ;
    barWidth = down.Cut ? Room.BarWidth : 0 ;
    barHeight = across.Cut ? Room.BarHeight : 0 ;
  }
  place.Zoom = Zoom ;
  place.Window.left = across.From - frame.left ;
  place.Window.top = down.From - frame.top ;
  place.Window.right = across.From + across.Size + barWidth + frame.right ;
  place.Window.bottom = down.From + down.Size + barHeight + frame.bottom ;
  place.XOffset = across.Offset ;
  place.YOffset = down.Offset ;
  place.Across = across.Cut ;
  place.Down = down.Cut ;
  place.Part = Part ;
  return (place) ;
}

// One direction of what a window is to show at another scale. Window: its size there now, Frame: what the frame and a scroll bar
// take of that, Least: the smallest window.
static PlaceSide SideKept (unsigned Size, double PartFrom, double PartSize, double Zoom, int Offset, int Window, int Frame, int Least)
{
  const int             shown = ZoomedSize (Size, Zoom) ;
  const int             part = Within (1, Round (PartSize * shown / Size), shown) ;
  PlaceSide             side = { 0, Window - Frame, Offset, false } ;

  if (Window <= Least && side.Size > part)
  {
    side.Size = part ;
    side.Offset = Round (PartFrom * shown / Size) ;
  }
  return (side) ;
}

RenderPlace PlaceScaled (unsigned Width, unsigned Height, const RenderPlace& Now, const RenderRoom& From, const RenderRoom& To)
{
  const int             shownWidth = ZoomedSize (Width, Now.Zoom) ;
  const int             shownHeight = ZoomedSize (Height, Now.Zoom) ;
  const int             frameWidth = To.Frame.left + To.Frame.right ;
  const int             frameHeight = To.Frame.top + To.Frame.bottom ;
  const PlaceSide       across = SideKept (Width, Now.Part.X, Now.Part.Width, Now.Zoom, Now.XOffset, Now.Window.right - Now.Window.left,
                                           From.Frame.left + From.Frame.right + (Now.Down ? From.BarWidth : 0), From.MinWidth) ;
  const PlaceSide       down = SideKept (Height, Now.Part.Y, Now.Part.Height, Now.Zoom, Now.YOffset, Now.Window.bottom - Now.Window.top,
                                         From.Frame.top + From.Frame.bottom + (Now.Across ? From.BarHeight : 0), From.MinHeight) ;
  int                   width = across.Size ;
  int                   height = down.Size ;
  int                   barWidth = 0 ;
  int                   barHeight = 0 ;
  RenderPlace           place = Now ;

  // (as in PlaceZoomed (): a scroll bar in one direction can make one necessary in the other)
  for (int i = 0 ; i < 3 ; i++)
  {
    width = std::max (across.Size, To.MinWidth - frameWidth - barWidth) ;
    height = std::max (down.Size, To.MinHeight - frameHeight - barHeight) ;
    place.Across = width < shownWidth ;
    place.Down = height < shownHeight ;
    barWidth = place.Down ? To.BarWidth : 0 ;
    barHeight = place.Across ? To.BarHeight : 0 ;
  }
  place.Window.right = place.Window.left + frameWidth + width + barWidth ;
  place.Window.bottom = place.Window.top + frameHeight + height + barHeight ;
  place.XOffset = Within (0, across.Offset, std::max (0, shownWidth - width)) ;
  place.YOffset = Within (0, down.Offset, std::max (0, shownHeight - height)) ;
  return (place) ;
}

// whether a window has more room for the picture than another, in one direction at least
static bool ShowsMore (const RenderPlace& a, const RenderPlace& b, const RenderRoom& Room)
{
  return ((a.Window.right - a.Window.left) - (a.Down ? Room.BarWidth : 0) > (b.Window.right - b.Window.left) - (b.Down ? Room.BarWidth : 0) ||
          (a.Window.bottom - a.Window.top) - (a.Across ? Room.BarHeight : 0) > (b.Window.bottom - b.Window.top) - (b.Across ? Room.BarHeight : 0)) ;
}

static bool SamePlace (const RenderPlace& a, const RenderPlace& b)
{
  return (a.Zoom == b.Zoom && EqualRect (&a.Window, &b.Window) && a.XOffset == b.XOffset && a.YOffset == b.YOffset &&
          a.Across == b.Across && a.Down == b.Down && a.Part.X == b.Part.X && a.Part.Y == b.Part.Y && a.Part.Width == b.Part.Width && a.Part.Height == b.Part.Height) ;
}

// Where a zoom begins, in one direction: the point of the picture that is to stay, and the part to show. The client area is
// Client pixels long, and all of the picture, Shown pixels long, lies in it from Edge on. At is the pointer in it; -1 stands
// for the middle of what is seen of the picture.
static void BeginSide (int At, int Client, int Edge, int Shown, unsigned Size, double *Point, double *PartFrom, double PartSize)
{
  const int             from = std::max (0, Edge) ;
  const int             seen = std::max (1, std::min (Client, Edge + Shown) - from) ;
  const double          at = At >= 0 ? Within (0, At - Edge, Shown - 1) + 0.5 : from + seen / 2.0 - Edge ;

  *Point = at * Size / Shown ;
  // a window that Windows does not make as small as the part shows more than that: the part is then taken out of what is seen,
  // around the point
  if ((seen - 1.0) * Size / Shown > PartSize)
    *PartFrom = Within (0.0, *Point - (at + Edge - from) / seen * PartSize, Size - PartSize) ;
}

RenderPlace ZoomPath::Next (unsigned Width, unsigned Height, const RenderPlace& Now, bool Maximized, const RECT& Client, const POINT *Pointer, double Zoom, const RenderRoom& Room)
{
  const bool            same = m_Begun && !Maximized && SamePlace (Now, m_Last) && m_Point.Pointer == (Pointer != NULL) &&
                               (Pointer == NULL || (Pointer->x == m_Pointer.x && Pointer->y == m_Pointer.y)) ;

  if (!same)
  {
    const int           width = Client.right - Client.left ;
    const int           height = Client.bottom - Client.top ;
    const RenderView    view = Maximized ? MaximizedView (Width, Height, width, height) :
                                           ScrolledView (ZoomedSize (Width, Now.Zoom), ZoomedSize (Height, Now.Zoom), Now.XOffset, Now.YOffset) ;
    int                 x = -1 ;
    int                 y = -1 ;

    m_Moved = false ;
    if (m_Begun && !Maximized && Now.Zoom == m_Last.Zoom && !EqualRect (&Now.Window, &m_Last.Window))
    {
      RECT there = m_Last.Window ;
      OffsetRect (&there, Now.Window.left - there.left, Now.Window.top - there.top) ;
      m_Moved = EqualRect (&Now.Window, &there) != 0 ;
    }
    m_Begun = true ;
    m_First = Now ;
    m_Part = Now.Part ;
    if (Maximized)
    {
      m_First.Zoom = 0 ;
      m_Part = WholePart (Width, Height) ;
    }
    m_Point.Pointer = Pointer != NULL ;
    if (Pointer != NULL)
    {
      // (over the frame or a scroll bar it is taken for the nearest point of the client area)
      m_Pointer = *Pointer ;
      m_Point.Screen.x = Within (Client.left, Pointer->x, Client.right - 1) ;
      m_Point.Screen.y = Within (Client.top, Pointer->y, Client.bottom - 1) ;
      x = m_Point.Screen.x - Client.left ;
      y = m_Point.Screen.y - Client.top ;
    }
    else
    {
      m_Point.Screen.x = Now.Window.left ;
      m_Point.Screen.y = Now.Window.top ;
    }
    BeginSide (x, width, view.Left, view.Width, Width, &m_Point.X, &m_Part.X, m_Part.Width) ;
    BeginSide (y, height, view.Top, view.Height, Height, &m_Point.Y, &m_Part.Y, m_Part.Height) ;
  }
  const RenderPlace     place = PlaceZoomed (Width, Height, m_Part, Zoom, m_Point, Room) ;
  if (Zoom == m_First.Zoom && !(m_Moved && ShowsMore (place, m_First, Room)))
    return (m_First) ;
  return (place) ;
}

}
