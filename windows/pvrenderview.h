//******************************************************************************
///
/// @file windows/pvrenderview.h
///
/// Where the picture is in the render window, and where the window goes when
/// the zoom changes: what needs no window. The window is in pvdisplay.cpp, and
/// in pvpicturewin.cpp for a picture file.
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

#ifndef PVRENDERVIEW_H_INCLUDED
#define PVRENDERVIEW_H_INCLUDED

#include <windows.h>

#include <string>

namespace povwin
{

// ---- the bitmap that the window draws ---------------------------------------------------------------------------------

// Its rows have a multiple of four bytes each, and the last row of the picture is the first in it. With 64-bit numbers: a picture that can
// be rendered may have more bytes than 32 bits can count.
unsigned long long BitmapRowBytes (unsigned Width, int BitsPerPixel) ;
inline unsigned long long BitmapRowStart (unsigned Height, unsigned y, unsigned long long RowBytes) { return ((Height - 1ull - y) * RowBytes) ; }
// Windows draws no bitmap of 2^31 bytes or more (StretchDIBits () gives 0 then): with 24 bits a pixel none larger than 26,754 x 26,754
bool BitmapCanBeDrawn (unsigned Width, unsigned Height, int BitsPerPixel) ;

// ---- the picture in the window ----------------------------------------------------------------------------------------

// Both ways of drawing the picture, StretchDIBits () with STRETCH_DELETESCANS and the HDR presenter, put at each pixel of
// the screen the pixel of the picture that lies under its center. Everything here follows that rule, so that the pixel
// said to be at a point is the one that is seen there. (Where the center lies on the edge between two pixels, a graphics
// card can round the other way and show the one before.)

// Where the picture lies in the client area: the rectangle that all of it takes up, also where it reaches beyond the
// client area
struct RenderView
{
  int                   Left ;
  int                   Top ;
  int                   Width ;                     // at least 1, as is Height
  int                   Height ;
} ;

// the view of a maximized window: all of the picture, as large as the client area has room for, in its middle
RenderView MaximizedView (unsigned Width, unsigned Height, int ClientWidth, int ClientHeight) ;
// the view of any other window: the picture at the size it is shown at, scrolled by these offsets
RenderView ScrolledView (int ShownWidth, int ShownHeight, int XOffset, int YOffset) ;

// The pixel of a picture of Width x Height pixels that is seen at a point of the client area. False beside the picture:
// the pixel is then the one nearest to the point.
bool ViewPixel (const RenderView& View, unsigned Width, unsigned Height, POINT At, POINT *Pixel) ;

// The rectangle of the client area to paint when the pixels from x1, y1 to x2, y2 have changed: these pixels at one
// screen pixel each, otherwise a little more than they cover, so that no edge of a block stays as it was
RECT ViewBlock (const RenderView& View, unsigned Width, unsigned Height, unsigned x1, unsigned y1, unsigned x2, unsigned y2) ;

// the point of the client area nearest to At where the picture is seen: the corners of a selection stay on the picture
POINT ViewPoint (const RenderView& View, const RECT& Client, POINT At) ;
// Whether a drag from one point of the screen to another has gone far enough to select an area. Anything less is a click, at
// every zoom, even where a single screen pixel stands for many of the picture.
bool IsSelection (POINT From, POINT To) ;
// The pixels that a selection from one point to another holds, whichever was first: left and top are the first of them,
// right and bottom the last. A screen pixel that stands for several pixels of the picture selects them all.
RECT ViewSelection (const RenderView& View, unsigned Width, unsigned Height, POINT From, POINT To) ;
// The options for a render of just these pixels, with a space in front. They give the places in the picture, 0 to 1, where the area
// starts and ends. The renderer takes the pixel at the first, and the one before the pixel at the second (View::StartRender () in
// source/backend/scene/view.cpp): so both lie in the middle of a pixel, where no rounding can make it another one. The edges of the
// picture are 0 and 1: an area that reaches one of them does so also when it is kept for a render of another size.
std::string RegionOptions (const RECT& Pixels, unsigned Width, unsigned Height) ;

// ---- the zoom ---------------------------------------------------------------------------------------------------------

// the next larger or smaller of the zoom steps (1/16 to 16 times); from a zoom between two of them, the nearer one that way
double NextZoom (double Zoom, bool In) ;
// the zoom that makes the whole picture fit, never above 1
double FitZoom (unsigned Width, unsigned Height, int AvailableWidth, int AvailableHeight) ;
// a picture's side at a zoom, in pixels of the screen: at least 1
int ZoomedSize (unsigned Size, double Zoom) ;
// The zoom that the window of a real-time render opens with. Percent: what the user has written into the settings file, or 0. Then it
// is 2 for a small picture, which is small to be rendered fast, not to be seen small: for one whose window, with its frame, then takes
// no more than half of the room that its monitor has for a new window (Largest), across and down. It is 1 for any other, as for all
// other renders.
double RealTimeZoom (unsigned Width, unsigned Height, const RECT& Frame, const SIZE& Largest, int Percent) ;
// the title of a render's window at this zoom: what it says otherwise, and the zoom unless the picture has its own size
std::string ZoomTitle (const std::string& Caption, double Zoom) ;

// What the window is there to show, in pixels of the picture and fractions of them: all of it, or the part that the user
// has made the window as large as. A zoom enlarges this part, and the window with it.
struct RenderPart
{
  double                X ;
  double                Y ;
  double                Width ;
  double                Height ;
} ;

// how the render window shows its picture when it is not maximized
struct RenderPlace
{
  double                Zoom ;
  RECT                  Window ;                    // on the screen, with its frame
  int                   XOffset ;                   // how far the picture is scrolled, in pixels of the screen
  int                   YOffset ;
  bool                  Across ;                    // it has a scroll bar along the bottom
  bool                  Down ;                      // ... down the right side
  RenderPart            Part ;
} ;

// the room there is for the window, and what it needs beside the picture
struct RenderRoom
{
  RECT                  Work ;                      // the work area of the monitor
  RECT                  Frame ;                     // the frame's width on each side, at the top with the title bar
  int                   BarWidth ;                  // of a scroll bar down the right side
  int                   BarHeight ;                 // of one along the bottom
  int                   MinWidth ;                  // Windows makes no window smaller than this
  int                   MinHeight ;
} ;

RenderPart WholePart (unsigned Width, unsigned Height) ;
// The part that a client area of this size shows of a picture at this zoom and these offsets: it becomes the window's when
// the user has sized the window. In a direction in which the picture shows from end to end it is all of it.
RenderPart PartShown (unsigned Width, unsigned Height, double Zoom, int XOffset, int YOffset, int ClientWidth, int ClientHeight) ;
// the part after the window has been scrolled by dx, dy pixels of the screen: it goes along, within the picture
RenderPart PartScrolled (const RenderPart& Part, unsigned Width, unsigned Height, double Zoom, int dx, int dy) ;

// The scroll bars (along the bottom, down the right side) that a window needs whose client area is Width x Height without any.
// One takes room from the other direction, which may then need one as well. Across and Down say which it has: two that are only
// needed because of each other stay.
void BarsNeeded (int Width, int Height, int ShownWidth, int ShownHeight, const RenderRoom& Room, bool *Across, bool *Down) ;

// The size of a new window with its frame: as large as the picture needs, but no larger than this. If it shows only part of the
// picture in one direction, it has room for the scroll bar in the other: that one then needs none.
SIZE OpeningSize (int ShownWidth, int ShownHeight, const RenderRoom& Room, const SIZE& Largest) ;

// What stays where it is when the zoom changes. With the pointer: the point X, Y of the picture stays under it, at Screen.
// Without: Screen is the window's top left corner, which stays if there is room, and X, Y stays in the middle.
struct ZoomPoint
{
  bool                  Pointer ;
  POINT                 Screen ;
  double                X ;
  double                Y ;
} ;

// The window at another zoom. The part is laid onto the screen at its new size, so that what is to stay stays; the window
// with its frame is as much of it as lies within the work area. What is cut off there is reached by scrolling, and comes
// back when there is room again. A window that is wider or higher than that, because Windows makes none smaller, shows more
// of the picture, or black beside it at the right or below; what is to stay is then as near to its place as it can be.
RenderPlace PlaceZoomed (unsigned Width, unsigned Height, const RenderPart& Part, double Zoom, const ZoomPoint& Point, const RenderRoom& Room) ;

// The window when it comes to a monitor of another scale, or when its own gets another one. From is the room where it was, To the
// room there; of both only the frame, the scroll bars and the smallest window count, which have another size at each scale. A
// pixel of the picture does not: the window shows what it showed, at the same zoom and as far scrolled, and its client area
// keeps its size. Only one that was larger than what it is there to show, because Windows makes no smaller window, is made for
// that again. Its corner stays.
RenderPlace PlaceScaled (unsigned Width, unsigned Height, const RenderPlace& Now, const RenderRoom& From, const RenderRoom& To) ;

// One change of the zoom after the other. As long as the pointer has not moved, and the window is as the last one left it, the
// next one keeps the same exact point of the picture in its place, and a zoom that was there before brings back the window
// as it was then: in and out again ends where it began. Only a window that a zoom had to cut off at an edge of the screen, and
// that has been moved away from there, comes back with all that there is room for.
class ZoomPath
{
  public:
    ZoomPath (void) : m_Begun (false), m_Moved (false) {}
    // The window for the next zoom, from how it is now. Client is its client area on the screen, Pointer the mouse there or
    // NULL. A maximized window shows all of the picture, and goes back to a normal size with all of it.
    RenderPlace Next (unsigned Width, unsigned Height, const RenderPlace& Now, bool Maximized, const RECT& Client, const POINT *Pointer, double Zoom, const RenderRoom& Room) ;
    // the window as Windows has made it for that
    void Done (const RenderPlace& Now) { m_Last = Now ; }
    void Forget (void) { m_Begun = false ; }

  private:
    bool                  m_Begun ;
    bool                  m_Moved ;                 // m_First is as large as an earlier change made it, in another place
    POINT                 m_Pointer ;
    ZoomPoint             m_Point ;
    RenderPart            m_Part ;
    RenderPlace           m_First ;                 // before the first of these changes; zoom 0: maximized, there is no way back
    RenderPlace           m_Last ;
} ;

}

#endif
