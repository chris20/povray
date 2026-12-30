//******************************************************************************
///
/// @file windows/pvrenderview.cpp
///
/// Where the picture is in the render window: what needs no window (see
/// pvrenderview.h).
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

namespace povwin
{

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

RECT ViewSelection (const RenderView& View, unsigned Width, unsigned Height, POINT From, POINT To)
{
  RECT                  pixels ;

  PixelsUnder (std::min (From.x, To.x) - View.Left, std::max (From.x, To.x) - View.Left, Width, View.Width, &pixels.left, &pixels.right) ;
  PixelsUnder (std::min (From.y, To.y) - View.Top, std::max (From.y, To.y) - View.Top, Height, View.Height, &pixels.top, &pixels.bottom) ;
  return (pixels) ;
}

}
