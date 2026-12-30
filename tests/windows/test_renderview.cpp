//******************************************************************************
///
/// @file tests/windows/test_renderview.cpp
///
/// Tests of windows/pvrenderview.cpp: where the picture is in the render window,
/// which pixel of it is at a point, what a block of it covers, what a selection
/// holds.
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
#include "pvpicture.h"

#include <algorithm>
#include <vector>

#include "check.h"

using namespace povwin ;

namespace
{

POINT At (int x, int y)
{
  POINT p = { x, y } ;
  return (p) ;
}

// a rectangle as text, so that a failed check shows all of it
std::string Text (int left, int top, int right, int bottom)
{
  char str [100] ;
  sprintf_s (str, "%d %d %d %d", left, top, right, bottom) ;
  return (str) ;
}

std::string Text (const RECT& r)
{
  return (Text (r.left, r.top, r.right, r.bottom)) ;
}

std::string Text (const RenderView& v)
{
  return (Text (v.Left, v.Top, v.Width, v.Height)) ;
}

struct Size
{
  unsigned Width ;
  unsigned Height ;
} ;

// ordinary, odd, long and narrow, tiny
const Size Sizes [] = { { 400, 225 }, { 641, 479 }, { 1000, 3 }, { 33, 700 }, { 7, 5 }, { 1, 1 } } ;
const double Zooms [] = { 1.0 / 16, 1.0 / 12, 1.0 / 8, 1.0 / 6, 1.0 / 4, 1.0 / 3, 0.43, 1.0 / 2, 2.0 / 3, 1.0, 1.5, 2.0, 3.0, 4.0, 6.0, 8.0, 12.0, 16.0 } ;

// A picture whose pixels say where they are, drawn by GDI as the render window draws its own: into Client, from the bitmap's
// bottom row up, 24 bits a pixel.
struct Drawing
{
  Drawing (const Size& Picture, const RenderView& View, int ClientWidth, int ClientHeight) : Width (ClientWidth), Height (ClientHeight), Pixels (NULL)
  {
    const int pitch = (Picture.Width * 3 + 3) & ~3 ;
    std::vector<unsigned char> bits ((size_t) pitch * Picture.Height) ;
    for (unsigned y = 0 ; y < Picture.Height ; y++)
    {
      unsigned char *p = &bits [(size_t) pitch * (Picture.Height - 1 - y)] ;
      for (unsigned x = 0 ; x < Picture.Width ; x++)
      {
        *p++ = (unsigned char) x ;
        *p++ = (unsigned char) y ;
        *p++ = (unsigned char) (128 | x >> 8 << 4 | y >> 8) ;           // (never 0: that is where no picture is)
      }
    }
    BITMAPINFO from = { { sizeof (BITMAPINFOHEADER), (LONG) Picture.Width, (LONG) Picture.Height, 1, 24, BI_RGB } } ;
    BITMAPINFO to = { { sizeof (BITMAPINFOHEADER), ClientWidth, -ClientHeight, 1, 32, BI_RGB } } ;
    void *surface = NULL ;
    Dc = CreateCompatibleDC (NULL) ;
    Bitmap = CreateDIBSection (Dc, &to, DIB_RGB_COLORS, &surface, NULL, 0) ;
    if (Dc == NULL || Bitmap == NULL)
      return ;
    Before = SelectObject (Dc, Bitmap) ;
    SetStretchBltMode (Dc, STRETCH_DELETESCANS) ;
    if (StretchDIBits (Dc, View.Left, View.Top, View.Width, View.Height, 0, 0, Picture.Width, Picture.Height, &bits [0], &from, DIB_RGB_COLORS, SRCCOPY) > 0)
      Pixels = (const DWORD *) surface ;
    GdiFlush () ;
  }

  ~Drawing ()
  {
    if (Dc != NULL && Bitmap != NULL)
      SelectObject (Dc, Before) ;
    DeleteObject (Bitmap) ;
    DeleteDC (Dc) ;
  }

  // how many pixels of the client area show another pixel of the picture than ViewPixel () says, or a picture where it says that there is none
  int Wrong (const Size& Picture, const RenderView& View) const
  {
    int wrong = 0 ;
    for (int y = 0 ; y < Height ; y++)
    {
      for (int x = 0 ; x < Width ; x++)
      {
        POINT p ;
        DWORD want = 0 ;
        if (ViewPixel (View, Picture.Width, Picture.Height, At (x, y), &p))
          want = (DWORD) (128 | p.x >> 8 << 4 | p.y >> 8) << 16 | (DWORD) (p.y & 255) << 8 | (DWORD) (p.x & 255) ;
        wrong += (Pixels [y * Width + x] & 0xffffff) != want ;
      }
    }
    return (wrong) ;
  }

  int                   Width ;
  int                   Height ;
  HDC                   Dc ;
  HBITMAP               Bitmap ;
  HGDIOBJ               Before ;
  const DWORD           *Pixels ;                   // NULL when it could not be drawn
} ;

}

TEST_GROUP (ViewMaximized)
{
  // as large as fits: the full height, 1017 x 400 / 225 = 1808 pixels wide; the full width, 3840 x 2500 / 6000 = 1600 high
  CHECK_EQ (Text (MaximizedView (400, 225, 1920, 1017)), Text (56, 0, 1808, 1017)) ;
  CHECK_EQ (Text (MaximizedView (6000, 2500, 3840, 2057)), Text (0, 228, 3840, 1600)) ;
  CHECK_EQ (Text (MaximizedView (100, 100, 640, 480)), Text (80, 0, 480, 480)) ;
  // so long that less than a pixel would be left of its other side
  CHECK_EQ (Text (MaximizedView (16384, 1, 1000, 500)), Text (0, 249, 1000, 1)) ;
  CHECK_EQ (Text (MaximizedView (1, 16384, 1000, 500)), Text (499, 0, 1, 500)) ;
  // no room at all
  CHECK_EQ (Text (MaximizedView (640, 480, 0, 0)), Text (0, 0, 1, 1)) ;
}

TEST_GROUP (ViewPixels)
{
  POINT p ;

  // one pixel to a pixel: the point and the offsets
  RenderView view = ScrolledView (400, 225, 30, 7) ;
  CHECK_EQ (Text (view), Text (-30, -7, 400, 225)) ;
  CHECK (ViewPixel (view, 400, 225, At (100, 50), &p)) ;
  CHECK_EQ (p.x, 130) ;
  CHECK_EQ (p.y, 57) ;
  CHECK (ViewPixel (view, 400, 225, At (-30, -7), &p)) ;
  CHECK_EQ (p.x, 0) ;
  CHECK (ViewPixel (view, 400, 225, At (369, 217), &p)) ;
  CHECK_EQ (p.x, 399) ;
  CHECK_EQ (p.y, 224) ;
  // beside the picture: the nearest pixel
  CHECK (!ViewPixel (view, 400, 225, At (370, 50), &p)) ;
  CHECK_EQ (p.x, 399) ;
  CHECK_EQ (p.y, 57) ;
  CHECK (!ViewPixel (view, 400, 225, At (-1000, 5000), &p)) ;
  CHECK_EQ (p.x, 0) ;
  CHECK_EQ (p.y, 224) ;

  // twice as large; half as large, where each pixel of the screen shows the second of the two that it stands for
  view = ScrolledView (800, 450, 0, 0) ;
  ViewPixel (view, 400, 225, At (101, 100), &p) ;
  CHECK_EQ (p.x, 50) ;
  CHECK_EQ (p.y, 50) ;
  view = ScrolledView (200, 112, 0, 0) ;
  ViewPixel (view, 400, 224, At (10, 0), &p) ;
  CHECK_EQ (p.x, 21) ;
  CHECK_EQ (p.y, 1) ;

  // the largest there are: 16384 pixels at 16 times
  view = ScrolledView (262144, 262144, 262143, 262140) ;
  CHECK (ViewPixel (view, 16384, 16384, At (0, 0), &p)) ;
  CHECK_EQ (p.x, 16383) ;
  CHECK_EQ (p.y, 16383) ;
}

// The rule of pvrenderview.h, that the pixel at a point is the one seen there, against GDI itself: at every zoom, scrolled to
// three places, and in a maximized window
TEST_GROUP (ViewAsDrawn)
{
  const int ClientWidth = 300 ;
  const int ClientHeight = 200 ;

  for (const Size& s : Sizes)
  {
    RenderView view = MaximizedView (s.Width, s.Height, ClientWidth, ClientHeight) ;
    CHECK_CONTEXT ("%u x %u, maximized", s.Width, s.Height) ;
    Drawing maximized (s, view, ClientWidth, ClientHeight) ;
    if (!CHECK (maximized.Pixels != NULL))
      return ;
    CHECK_EQ (maximized.Wrong (s, view), 0) ;
    for (double zoom : Zooms)
    {
      const int width = ZoomedSize (s.Width, zoom) ;
      const int height = ZoomedSize (s.Height, zoom) ;
      for (int part = 0 ; part <= 2 ; part++)
      {
        view = ScrolledView (width, height, std::max (0, width - ClientWidth) * part / 2, std::max (0, height - ClientHeight) * part / 2) ;
        CHECK_CONTEXT ("%u x %u at %.4f, scrolled to %d, %d", s.Width, s.Height, zoom, -view.Left, -view.Top) ;
        Drawing drawing (s, view, ClientWidth, ClientHeight) ;
        if (CHECK (drawing.Pixels != NULL))
          CHECK_EQ (drawing.Wrong (s, view), 0) ;
      }
    }
  }
}

TEST_GROUP (ViewBlocks)
{
  // one pixel to a pixel: these pixels and no others
  CHECK_EQ (Text (ViewBlock (ScrolledView (400, 225, 30, 7), 400, 225, 64, 32, 95, 63)), Text (34, 25, 66, 57)) ;
  CHECK_EQ (Text (ViewBlock (ScrolledView (400, 225, 0, 0), 400, 225, 0, 0, 399, 224)), Text (0, 0, 400, 225)) ;
  // twice as large, with a pixel more on each side
  CHECK_EQ (Text (ViewBlock (ScrolledView (800, 450, 30, 7), 400, 225, 64, 32, 95, 63)), Text (97, 56, 163, 122)) ;
  // the largest there are
  CHECK_EQ (Text (ViewBlock (ScrolledView (262144, 262144, 262000, 0), 16384, 16384, 16383, 0, 16383, 0)), Text (127, -1, 145, 17)) ;

  // Every pixel of the screen lies in the rectangle of the block whose pixel it shows, and so does its neighbor on each side: a picture
  // that arrives in blocks is painted whole, whatever its size and zoom.
  for (const Size& s : Sizes)
  {
    for (double zoom : Zooms)
    {
      const unsigned block = 8 ;
      const RenderView view = ScrolledView (ZoomedSize (s.Width, zoom), ZoomedSize (s.Height, zoom), 17, 3) ;
      const int spareX = view.Width == (int) s.Width ? 0 : 1 ;
      const int spareY = view.Height == (int) s.Height ? 0 : 1 ;
      int missed = 0 ;
      POINT p ;
      for (int x = 0 ; x < view.Width ; x++)
      {
        ViewPixel (view, s.Width, s.Height, At (view.Left + x, view.Top), &p) ;
        const unsigned first = p.x / block * block ;
        const RECT r = ViewBlock (view, s.Width, s.Height, first, 0, std::min (first + block, s.Width) - 1, 0) ;
        missed += view.Left + x < r.left + spareX || view.Left + x >= r.right - spareX ;
      }
      for (int y = 0 ; y < view.Height ; y++)
      {
        ViewPixel (view, s.Width, s.Height, At (view.Left, view.Top + y), &p) ;
        const unsigned first = p.y / block * block ;
        const RECT r = ViewBlock (view, s.Width, s.Height, 0, first, 0, std::min (first + block, s.Height) - 1) ;
        missed += view.Top + y < r.top + spareY || view.Top + y >= r.bottom - spareY ;
      }
      CHECK_CONTEXT ("%u x %u at %.4f", s.Width, s.Height, zoom) ;
      CHECK_EQ (missed, 0) ;
    }
  }
}

TEST_GROUP (ViewSelections)
{
  const RECT client = { 0, 0, 300, 200 } ;

  // the corners stay where the picture is seen: in the client area, and on the picture where that is smaller
  RenderView view = ScrolledView (400, 225, 30, 7) ;
  POINT p = ViewPoint (view, client, At (-50, 700)) ;
  CHECK_EQ (p.x, 0) ;
  CHECK_EQ (p.y, 199) ;
  p = ViewPoint (view, client, At (120, 60)) ;
  CHECK_EQ (p.x, 120) ;
  CHECK_EQ (p.y, 60) ;
  p = ViewPoint (ScrolledView (100, 56, 0, 0), client, At (250, 100)) ;
  CHECK_EQ (p.x, 99) ;
  CHECK_EQ (p.y, 55) ;
  p = ViewPoint (MaximizedView (100, 100, 300, 200), client, At (3, 100)) ;
  CHECK_EQ (p.x, 50) ;
  CHECK_EQ (p.y, 100) ;

  // one pixel to a pixel: the points and the offsets, whichever corner was first
  CHECK_EQ (Text (ViewSelection (view, 400, 225, At (50, 40), At (200, 120))), Text (80, 47, 230, 127)) ;
  CHECK_EQ (Text (ViewSelection (view, 400, 225, At (200, 40), At (50, 120))), Text (80, 47, 230, 127)) ;
  // twice as large: half a pixel selects it
  CHECK_EQ (Text (ViewSelection (ScrolledView (800, 450, 0, 0), 400, 225, At (21, 40), At (40, 81))), Text (10, 20, 20, 40)) ;
  // half as large: both pixels that each one of the screen stands for
  CHECK_EQ (Text (ViewSelection (ScrolledView (200, 112, 0, 0), 400, 224, At (10, 0), At (20, 4))), Text (20, 0, 41, 9)) ;

  for (const Size& s : Sizes)
  {
    for (double zoom : Zooms)
    {
      view = ScrolledView (ZoomedSize (s.Width, zoom), ZoomedSize (s.Height, zoom), 5, 11) ;
      CHECK_CONTEXT ("%u x %u at %.4f", s.Width, s.Height, zoom) ;
      // from corner to corner all of the picture, at any zoom
      const POINT last = At (view.Left + view.Width - 1, view.Top + view.Height - 1) ;
      CHECK_EQ (Text (ViewSelection (view, s.Width, s.Height, At (view.Left, view.Top), last)), Text (0, 0, s.Width - 1, s.Height - 1)) ;
      // the pixel that is seen at a point belongs to what is selected there; and smaller than life, one screen pixel after the other
      // selects every pixel of the picture once
      int outside = 0 ;
      int gaps = 0 ;
      int next = 0 ;
      for (int x = 0 ; x < view.Width ; x++)
      {
        const RECT r = ViewSelection (view, s.Width, s.Height, At (view.Left + x, view.Top), At (view.Left + x, view.Top)) ;
        ViewPixel (view, s.Width, s.Height, At (view.Left + x, view.Top), &p) ;
        outside += p.x < r.left || p.x > r.right ;
        gaps += zoom < 1.0 && r.left != next ;
        next = r.right + 1 ;
      }
      CHECK_EQ (outside, 0) ;
      CHECK_EQ (gaps, 0) ;
    }
  }
}
