//******************************************************************************
///
/// @file windows/pvrenderview.h
///
/// Where the picture is in the render window: what needs no window. The window
/// is in pvdisplay.cpp, and in pvpicturewin.cpp for a picture file.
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

namespace povwin
{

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
// The pixels that a selection from one point to another holds, whichever was first: left and top are the first of them,
// right and bottom the last. A screen pixel that stands for several pixels of the picture selects them all.
RECT ViewSelection (const RenderView& View, unsigned Width, unsigned Height, POINT From, POINT To) ;

}

#endif
