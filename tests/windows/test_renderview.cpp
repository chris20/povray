//******************************************************************************
///
/// @file tests/windows/test_renderview.cpp
///
/// Tests of windows/pvrenderview.cpp: where the picture is in the render window,
/// which pixel of it is at a point, what a block of it covers, what a selection
/// holds, and where the window goes when the zoom changes.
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
#include "pvdpi.h"

#include <algorithm>
#include <map>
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

// The bitmap's rows: a multiple of four bytes each, the picture's last row first. That Windows draws one of 2^31 - 1 bytes and none of 2^31
// was tried with StretchDIBits () on Windows 11.
TEST_GROUP (ViewBitmap)
{
  struct Row { unsigned Width ; int Bits ; unsigned long long Bytes ; } ;
  static const Row rows [] =
  {
    { 1, 24, 4 }, { 2, 24, 8 }, { 4, 24, 12 }, { 5, 24, 16 }, { 640, 24, 1920 }, { 26755, 24, 80268 }, { 1500000000, 24, 4500000000ull }, { 4294967295u, 24, 12884901888ull },
    { 1, 8, 4 }, { 4, 8, 4 }, { 5, 8, 8 }, { 640, 8, 640 }, { 4294967295u, 8, 4294967296ull },
  } ;
  for (const Row& r : rows)
  {
    CHECK_CONTEXT ("%u pixels of %d bits", r.Width, r.Bits) ;
    CHECK_EQ (BitmapRowBytes (r.Width, r.Bits), r.Bytes) ;
  }

  CHECK_EQ (BitmapRowStart (480, 479, 1920), 0ull) ;
  CHECK_EQ (BitmapRowStart (480, 478, 1920), 1920ull) ;
  CHECK_EQ (BitmapRowStart (480, 0, 1920), 479ull * 1920) ;
  // the first row of 26,755 x 26,755 pixels begins beyond what 31 bits can count, that of 65,536 x 65,536 beyond 32
  CHECK_EQ (BitmapRowStart (26755, 0, 80268), 2147490072ull) ;
  CHECK_EQ (BitmapRowStart (65536, 0, 196608), 12884705280ull) ;
  CHECK_EQ (BitmapRowStart (65536, 65535, 196608), 0ull) ;

  struct Size { unsigned Width ; unsigned Height ; int Bits ; bool Drawn ; } ;
  static const Size sizes [] =
  {
    { 1, 1, 24, true }, { 0, 5, 24, false }, { 5, 0, 24, false },
    { 16384, 16384, 24, true },                             // the largest picture file that can be opened
    { 26754, 26754, 24, true }, { 26754, 26755, 24, true }, { 26754, 26756, 24, false }, { 26755, 26755, 24, false },
    { 10922, 65535, 24, true }, { 10922, 65536, 24, false },            // 2^31 bytes exactly
    { 46340, 46340, 8, true }, { 46341, 46341, 8, false }, { 46341, 46341, 24, false },
    { 4294967295u, 1, 24, false }, { 1, 4294967295u, 8, false }, { 4294967295u, 4294967295u, 24, false },
  } ;
  for (const Size& s : sizes)
  {
    CHECK_CONTEXT ("%u x %u with %d bits", s.Width, s.Height, s.Bits) ;
    CHECK_EQ (BitmapCanBeDrawn (s.Width, s.Height, s.Bits), s.Drawn) ;
  }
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

// what the renderer makes of the two places in one direction (View::StartRender () in source/backend/scene/view.cpp), which reach it as floats
static void Rendered (float Start, float End, unsigned Size, int *First, int *Last)
{
  const double start = Start ;
  const double end = End ;

  *First = start >= 0.0 && start < 1.0 ? int (double (Size) * start) : int (start) - 1 ;
  *Last = end >= 0.0 && end <= 1.0 ? int (double (Size) * end) - 1 : int (end - 1) ;
}

// what is rendered of an area when the picture is rendered with another size than the one at which it was marked
static bool RenderedArea (const RECT& Marked, unsigned Size, unsigned Now, RECT *Area)
{
  double                sc, sr, ec, er ;
  int                   left, top, right, bottom ;

  if (sscanf_s (RegionOptions (Marked, Size, Size).c_str (), " +sc%lf +sr%lf +ec%lf +er%lf", &sc, &sr, &ec, &er) != 4)
    return (false) ;
  Rendered ((float) sc, (float) ec, Now, &left, &right) ;
  Rendered ((float) sr, (float) er, Now, &top, &bottom) ;
  SetRect (Area, left, top, right, bottom) ;
  return (true) ;
}

TEST_GROUP (ViewRegions)
{
  const RECT part = { 100, 60, 109, 69 } ;
  CHECK_EQ (RegionOptions (part, 800, 600), std::string (" +sc0.125625 +sr0.100833 +ec0.138125 +er0.117500")) ;
  const RECT all = { 0, 0, 799, 599 } ;
  CHECK_EQ (RegionOptions (all, 800, 600), std::string (" +sc0.000000 +sr0.000000 +ec1.000000 +er1.000000")) ;

  // every column as the first of an area and as the last, and the rows with it: what is rendered is what was selected
  std::vector<unsigned> sizes ;
  for (unsigned n = 2 ; n <= 300 ; n++)
    sizes.push_back (n) ;
  for (unsigned n : { 640u, 799u, 1024u, 1366u, 1920u, 3840u, 7680u, 10007u, 16384u, 26755u, 65535u })
    sizes.push_back (n) ;
  for (unsigned n : sizes)
  {
    int wrong = 0 ;
    for (unsigned x = 0 ; x < n ; x++)
    {
      const RECT r = { (LONG) x, (LONG) (n - 1 - x), (LONG) x, (LONG) (n - 1 - x) } ;
      RECT area ;
      wrong += !RenderedArea (r, n, n, &area) || !EqualRect (&area, &r) ;
    }
    CHECK_CONTEXT ("%u pixels", n) ;
    CHECK_EQ (wrong, 0) ;
  }

  // an area can be kept for the next renders, which may have another size: one that was marked from an edge reaches that edge
  for (unsigned marked : { 160u, 320u, 640u, 799u, 800u, 1024u, 1920u })
    for (unsigned now : { 80u, 320u, 640u, 799u, 1280u, 1600u, 1920u, 3200u, 3840u, 8000u, 16384u })
    {
      const RECT first = { 0, 0, (LONG) (marked / 2), (LONG) (marked / 3) } ;
      const RECT last = { (LONG) (marked / 2), (LONG) (marked / 3), (LONG) (marked - 1), (LONG) (marked - 1) } ;
      RECT area ;
      CHECK_CONTEXT ("marked at %u pixels, rendered at %u", marked, now) ;
      CHECK (RenderedArea (first, marked, now, &area)) ;
      CHECK_EQ (area.left, 0) ;
      CHECK_EQ (area.top, 0) ;
      CHECK (RenderedArea (last, marked, now, &area)) ;
      CHECK_EQ (area.right, (LONG) now - 1) ;
      CHECK_EQ (area.bottom, (LONG) now - 1) ;
    }
}

TEST_GROUP (ViewClicks)
{
  // a click, a hand that is not quite still, and a line: nothing is selected
  CHECK (!IsSelection (At (100, 100), At (100, 100))) ;
  CHECK (!IsSelection (At (100, 100), At (102, 102))) ;
  CHECK (!IsSelection (At (100, 100), At (98, 98))) ;
  CHECK (!IsSelection (At (100, 100), At (300, 102))) ;
  CHECK (!IsSelection (At (100, 100), At (99, 5))) ;
  // a small area, to any side
  CHECK (IsSelection (At (100, 100), At (103, 103))) ;
  CHECK (IsSelection (At (100, 100), At (97, 103))) ;
  CHECK (IsSelection (At (100, 100), At (103, 97))) ;
  CHECK (IsSelection (At (100, 100), At (97, 97))) ;
}

// ---- the zoom ---------------------------------------------------------------------------------------------------------

TEST_GROUP (ZoomTitles)
{
  CHECK_EQ (ZoomTitle ("45% complete", 1.0), std::string ("45% complete")) ;
  CHECK_EQ (ZoomTitle ("45% complete", 2.0), std::string ("45% complete - shown at 200%")) ;
  CHECK_EQ (ZoomTitle ("12,30 [0.030,0.134]", 2.0 / 3), std::string ("12,30 [0.030,0.134] - shown at 67%")) ;
  CHECK_EQ (ZoomTitle ("POV-Ray Render Window", 1.0 / 16), std::string ("POV-Ray Render Window - shown at 6%")) ;
}

TEST_GROUP (ZoomSteps)
{
  CHECK_NEAR (NextZoom (1.0, true), 1.5, 1e-9) ;
  CHECK_NEAR (NextZoom (1.0, false), 2.0 / 3, 1e-9) ;
  CHECK_NEAR (NextZoom (0.43, true), 0.5, 1e-9) ;
  CHECK_NEAR (NextZoom (0.43, false), 1.0 / 3, 1e-9) ;
  CHECK_NEAR (NextZoom (16.0, true), 16.0, 1e-9) ;
  CHECK_NEAR (NextZoom (1.0 / 16, false), 1.0 / 16, 1e-9) ;
  CHECK_NEAR (NextZoom (0.01, false), 0.01, 1e-9) ;                         // a huge picture made to fit: not enlarged by "out"
  CHECK_NEAR (NextZoom (0.01, true), 1.0 / 16, 1e-9) ;
  // up and down again is where it began
  double z = 1.0 / 16 ;
  int steps = 0 ;
  while (NextZoom (z, true) > z && steps < 100)
  {
    CHECK_NEAR (NextZoom (NextZoom (z, true), false), z, 1e-9) ;
    z = NextZoom (z, true) ;
    steps++ ;
  }
  CHECK_NEAR (z, 16.0, 1e-9) ;

  CHECK_NEAR (FitZoom (4000, 2000, 1000, 1000), 0.25, 1e-9) ;
  CHECK_NEAR (FitZoom (2000, 4000, 1000, 1000), 0.25, 1e-9) ;
  CHECK_NEAR (FitZoom (640, 480, 1000, 1000), 1.0, 1e-9) ;
  CHECK (FitZoom (640, 480, 0, -5) > 0.0) ;                                 // a window with no room

  // that of a real-time render: twice the size where the window then takes no more than half of the room. The room and the frame at
  // several scales are those of LargestNewWindow () and of Windows itself
  struct RealTimeCase { const char *What ; unsigned Width ; unsigned Height ; RECT Frame ; SIZE Largest ; int Percent ; double Zoom ; } ;
  const RealTimeCase realTime [] =
  {
    { "400 x 225 on 2880 x 1800 at 200%",       400, 225,   { 13, 58, 13, 13 },   { 2816, 1717 },   0,      2.0 },
    { "640 x 360 there",                        640, 360,   { 13, 58, 13, 13 },   { 2816, 1717 },   0,      2.0 },
    { "800 x 450 there",                        800, 450,   { 13, 58, 13, 13 },   { 2816, 1717 },   0,      1.0 },
    { "400 x 225 on full HD at 100%",           400, 225,   { 8, 31, 8, 8 },      { 1856, 1032 },   0,      2.0 },
    { "the same at 150%",                       400, 225,   { 11, 45, 11, 11 },   { 1856, 1019 },   0,      2.0 },
    { "640 x 360 on full HD",                   640, 360,   { 8, 31, 8, 8 },      { 1856, 1032 },   0,      1.0 },
    { "400 x 225 on 1366 x 768",                400, 225,   { 8, 31, 8, 8 },      { 1302, 720 },    0,      1.0 },
    { "just half of the width",                 492, 100,   { 8, 31, 8, 8 },      { 2000, 2000 },   0,      2.0 },
    { "one pixel more",                         493, 100,   { 8, 31, 8, 8 },      { 2000, 2000 },   0,      1.0 },
    { "just half of the height",                100, 480,   { 8, 31, 8, 9 },      { 2000, 2000 },   0,      2.0 },
    { "one pixel more",                         100, 481,   { 8, 31, 8, 9 },      { 2000, 2000 },   0,      1.0 },
    { "a monitor with no room",                 400, 225,   { 8, 31, 8, 8 },      { -64, -48 },     0,      1.0 },
    { "the user wants its own size",            400, 225,   { 13, 58, 13, 13 },   { 2816, 1717 },   100,    1.0 },
    { "the user wants three times",             400, 225,   { 13, 58, 13, 13 },   { 2816, 1717 },   300,    3.0 },
    { "... of a large one too",                 1920, 1080, { 8, 31, 8, 8 },      { 1856, 1032 },   300,    3.0 },
    { "half the size",                          1920, 1080, { 8, 31, 8, 8 },      { 1856, 1032 },   50,     0.5 },
    { "less than there is",                     400, 225,   { 8, 31, 8, 8 },      { 1856, 1032 },   1,      1.0 / 16 },
    { "more than there is",                     400, 225,   { 8, 31, 8, 8 },      { 1856, 1032 },   100000, 16.0 },
    { "no number that makes sense",             400, 225,   { 8, 31, 8, 8 },      { 1856, 1032 },   -200,   2.0 },
    { "the largest picture that there is",      4294967295u, 4294967295u, { 8, 31, 8, 8 }, { 1856, 1032 }, 0, 1.0 },
  } ;
  for (const RealTimeCase& c : realTime)
  {
    CHECK_CONTEXT ("the zoom of a real-time render: %s", c.What) ;
    CHECK_NEAR (RealTimeZoom (c.Width, c.Height, c.Frame, c.Largest, c.Percent), c.Zoom, 1e-9) ;
  }

  CHECK_EQ (ZoomedSize (1920, 0.5), 960) ;
  CHECK_EQ (ZoomedSize (3, 2.0 / 3), 2) ;
  CHECK_EQ (ZoomedSize (5, 1.0 / 16), 1) ;
}

namespace
{

RECT Rectangle (int left, int top, int right, int bottom)
{
  RECT r = { left, top, right, bottom } ;
  return (r) ;
}

// a full HD monitor with a taskbar of 40 pixels, and the frame and scroll bars of a window at 96 dpi
const RenderRoom FullHd = { { 0, 0, 1920, 1040 }, { 8, 31, 8, 8 }, 17, 17, 136, 39 } ;

RenderPlace Place (double Zoom, const RECT& Window, int XOffset, int YOffset, bool Across, bool Down, const RenderPart& Part)
{
  RenderPlace p = { Zoom, Window, XOffset, YOffset, Across, Down, Part } ;
  return (p) ;
}

std::string Text (const RenderPlace& p)
{
  char str [200] ;
  sprintf_s (str, "%d %d %d %d, scrolled %d %d%s%s", p.Window.left, p.Window.top, p.Window.right, p.Window.bottom, p.XOffset, p.YOffset,
             p.Across ? ", bar across" : "", p.Down ? ", bar down" : "") ;
  return (str) ;
}

// The client area on the screen of a window in this place, as Windows makes it: without the frame and the scroll bars it needs.
RECT ClientOf (const Size& s, const RenderPlace& p, const RenderRoom& room, bool *Across, bool *Down)
{
  RECT client = { p.Window.left + room.Frame.left, p.Window.top + room.Frame.top, p.Window.right - room.Frame.right, p.Window.bottom - room.Frame.bottom } ;
  *Across = p.Across ;
  *Down = p.Down ;
  BarsNeeded (client.right - client.left, client.bottom - client.top, ZoomedSize (s.Width, p.Zoom), ZoomedSize (s.Height, p.Zoom), room, Across, Down) ;
  client.right -= *Down ? room.BarWidth : 0 ;
  client.bottom -= *Across ? room.BarHeight : 0 ;
  return (client) ;
}

RECT ClientOf (const Size& s, const RenderPlace& p, const RenderRoom& room)
{
  bool across ;
  bool down ;
  return (ClientOf (s, p, room, &across, &down)) ;
}

// a window as large as the picture shows, or as somebody has made it: with the bars that it needs then
RenderPlace Opened (const Size& s, double Zoom, const RECT& Window, const RenderRoom& room)
{
  RenderPlace p = Place (Zoom, Window, 0, 0, false, false, WholePart (s.Width, s.Height)) ;
  bool across ;
  bool down ;
  ClientOf (s, p, room, &across, &down) ;
  p.Across = across ;
  p.Down = down ;
  return (p) ;
}

// one step of the zoom from this place, with the pointer at a point of the screen, or without
RenderPlace Zoomed (ZoomPath& path, const Size& s, const RenderPlace& now, const RenderRoom& room, double zoom, const POINT *pointer)
{
  RenderPlace p = path.Next (s.Width, s.Height, now, false, ClientOf (s, now, room), pointer, zoom, room) ;
  path.Done (p) ;
  return (p) ;
}

}

TEST_GROUP (ZoomBars)
{
  struct Case { int Width ; int Height ; int ShownWidth ; int ShownHeight ; bool HadAcross ; bool HadDown ; bool Across ; bool Down ; } ;
  static const Case cases [] =
  {
    { 800, 600, 800, 600, false, false, false, false },     // all of it is seen
    { 800, 620, 801, 600, false, false, true, false },      // too wide only: the bar along the bottom takes 17 pixels, of which there are 20
    { 800, 610, 801, 600, false, false, true, true },       // with that bar it is too high as well
    { 810, 600, 800, 601, false, false, true, true },       // the other way round
    { 817, 600, 800, 601, false, false, false, true },
    { 216, 129, 200, 113, false, false, false, false },     // all of it is seen without bars, and with both only 199 x 112 of it: either
    { 216, 129, 200, 113, true, true, true, true },         // way it stays as it is
    { 217, 130, 200, 113, true, true, false, false },       // now it fits beside the two bars
    { 217, 129, 200, 113, true, true, false, false },       // one of them is not needed, and without it the other is not
    { 216, 129, 200, 113, true, false, false, false },      // one bar does not keep itself
    { 100, 100, 200, 113, true, true, true, true },
  } ;

  for (const Case& c : cases)
  {
    bool across = c.HadAcross ;
    bool down = c.HadDown ;
    CHECK_CONTEXT ("%d x %d for %d x %d, with bars %d %d", c.Width, c.Height, c.ShownWidth, c.ShownHeight, c.HadAcross, c.HadDown) ;
    BarsNeeded (c.Width, c.Height, c.ShownWidth, c.ShownHeight, FullHd, &across, &down) ;
    CHECK_EQ (across, c.Across) ;
    CHECK_EQ (down, c.Down) ;
  }
}

// A new window shows all of the picture, or as much as there is room for. One that is cut off in one direction only has room for its
// scroll bar in the other, which so needs none.
TEST_GROUP (OpeningSizes)
{
  struct Case { int Width ; int Height ; int WindowWidth ; int WindowHeight ; bool Across ; bool Down ; } ;
  static const Case cases [] =
  {
    { 640, 480, 656, 519, false, false },                   // the frame is 16 pixels across and 39 down
    { 1280, 960, 1296, 999, false, false },
    { 1840, 993, 1856, 1032, false, false },                // it just fits
    { 1600, 1200, 1633, 1032, false, true },                // too high: the bar at the right has 17 pixels of its own
    { 1823, 1200, 1856, 1032, false, true },
    { 1824, 1200, 1856, 1032, true, true },                 // with that bar it is too wide as well
    { 2000, 600, 1856, 656, true, false },
    { 2000, 976, 1856, 1032, true, false },
    { 2000, 977, 1856, 1032, true, true },
    { 4000, 3000, 1856, 1032, true, true },
    { 100, 3000, 133, 1032, false, true },
  } ;
  const SIZE largest = { 1856, 1032 } ;

  for (const Case& c : cases)
  {
    CHECK_CONTEXT ("%d x %d", c.Width, c.Height) ;
    const SIZE size = OpeningSize (c.Width, c.Height, FullHd, largest) ;
    CHECK_EQ ((int) size.cx, c.WindowWidth) ;
    CHECK_EQ ((int) size.cy, c.WindowHeight) ;
    // and these are the bars that such a window gets
    bool across = false ;
    bool down = false ;
    BarsNeeded (size.cx - 16, size.cy - 39, c.Width, c.Height, FullHd, &across, &down) ;
    CHECK_EQ (across, c.Across) ;
    CHECK_EQ (down, c.Down) ;
  }
}

TEST_GROUP (ZoomParts)
{
  // the picture shows from end to end: all of it, also in one direction only
  RenderPart part = PartShown (400, 225, 2.0, 0, 0, 800, 450) ;
  CHECK_NEAR (part.Width, 400.0, 1e-9) ;
  CHECK_NEAR (part.Height, 225.0, 1e-9) ;
  part = PartShown (400, 225, 2.0, 0, 30, 900, 200) ;
  CHECK_NEAR (part.X, 0.0, 1e-9) ;
  CHECK_NEAR (part.Width, 400.0, 1e-9) ;
  CHECK_NEAR (part.Y, 15.0, 1e-9) ;
  CHECK_NEAR (part.Height, 100.0, 1e-9) ;
  // scrolling takes it along, and not beyond the picture
  part = PartScrolled (part, 400, 225, 2.0, 50, 40) ;
  CHECK_NEAR (part.X, 0.0, 1e-9) ;
  CHECK_NEAR (part.Y, 35.0, 1e-9) ;
  part = PartScrolled (part, 400, 225, 2.0, 0, 5000) ;
  CHECK_NEAR (part.Y, 125.0, 1e-9) ;
  part = PartScrolled (part, 400, 225, 2.0, 0, -5000) ;
  CHECK_NEAR (part.Y, 0.0, 1e-9) ;
}

// Each place is worked out by hand from the rules in pvrenderview.h
TEST_GROUP (ZoomPlaces)
{
  const Size small = { 400, 225 } ;
  const Size middle = { 800, 600 } ;
  const Size large = { 4000, 3000 } ;
  const RenderPart whole = WholePart (400, 225) ;
  const RenderPlace now = Place (1.0, Rectangle (500, 300, 916, 564), 0, 0, false, false, whole) ;

  {
    // The pointer at pixel 270, 82 of the picture. Twice as large, that pixel begins 540 pixels from the picture's left edge and 164
    // from its top: the window grows around it.
    const POINT pointer = At (508 + 270, 331 + 82) ;
    ZoomPath path ;
    CHECK_EQ (Text (Zoomed (path, small, now, FullHd, 2.0, &pointer)), Text (Place (2.0, Rectangle (229, 217, 1045, 706), 0, 0, false, false, whole))) ;
    // three times: 41 pixels do not fit at the left of the screen, and are reached with a scroll bar
    path.Forget () ;
    CHECK_EQ (Text (Zoomed (path, small, now, FullHd, 3.0, &pointer)), Text (Place (3.0, Rectangle (0, 135, 1175, 866), 41, 0, true, false, whole))) ;
    // a quarter: Windows makes the window 136 pixels wide, 20 more than the picture needs. They are at the right; the pixel stays.
    path.Forget () ;
    CHECK_EQ (Text (Zoomed (path, small, now, FullHd, 0.25, &pointer)), Text (Place (0.25, Rectangle (703, 362, 839, 457), 0, 0, false, false, whole))) ;
  }

  {
    // Pulled smaller by the user: 300 x 200 pixels of 800 x 600, from 100, 50 on. The pointer is at the pixel 250, 150.
    RenderPlace part = Place (1.0, Rectangle (600, 400, 933, 656), 100, 50, true, true, PartShown (800, 600, 1.0, 100, 50, 300, 200)) ;
    const POINT pointer = At (608 + 150, 431 + 100) ;
    ZoomPath path ;
    CHECK_EQ (Text (Zoomed (path, middle, part, FullHd, 2.0, &pointer)), Text (Place (2.0, Rectangle (449, 299, 1082, 755), 200, 100, true, true, whole))) ;
    path.Forget () ;
    CHECK_EQ (Text (Zoomed (path, middle, part, FullHd, 0.5, &pointer)), Text (Place (0.5, Rectangle (675, 450, 858, 606), 50, 25, true, true, whole))) ;
    // with the keys the corner stays
    path.Forget () ;
    CHECK_EQ (Text (Zoomed (path, middle, part, FullHd, 2.0, NULL)), Text (Place (2.0, Rectangle (600, 400, 1233, 856), 200, 100, true, true, whole))) ;
  }

  {
    // the keys: the corner stays as long as there is room to the right and below
    ZoomPath path ;
    CHECK_EQ (Text (Zoomed (path, small, now, FullHd, 2.0, NULL)), Text (Place (2.0, Rectangle (500, 300, 1316, 789), 0, 0, false, false, whole))) ;
    path.Forget () ;
    const RenderPlace corner = Place (1.0, Rectangle (1400, 700, 1816, 964), 0, 0, false, false, whole) ;
    CHECK_EQ (Text (Zoomed (path, small, corner, FullHd, 2.0, NULL)), Text (Place (2.0, Rectangle (1104, 551, 1920, 1040), 0, 0, false, false, whole))) ;
    // more than the screen has room for: the middle, 2000, 1500, stays in the middle of 1887 x 984
    path.Forget () ;
    const RenderPlace quarter = Place (0.25, Rectangle (100, 100, 1116, 889), 0, 0, false, false, WholePart (4000, 3000)) ;
    CHECK_EQ (Text (Zoomed (path, large, quarter, FullHd, 1.0, NULL)), Text (Place (1.0, Rectangle (0, 0, 1920, 1040), 1057, 1008, true, true, whole))) ;
  }

  {
    // In the corner of the screen, and a pixel of the picture cut off in each direction: both bars, though the window would hold all of it
    // without them. The pointer is at the first pixel that is seen at a quarter; that is the picture's pixel 2, 2.
    const POINT pointer = At (8, 31) ;
    ZoomPath path ;
    const RenderPlace corner = Place (0.25, Rectangle (0, 0, 136, 95), 0, 0, false, false, whole) ;
    CHECK_EQ (Text (Zoomed (path, small, corner, FullHd, 0.5, &pointer)), Text (Place (0.5, Rectangle (0, 0, 232, 168), 1, 1, true, true, whole))) ;
    CHECK_EQ (Text (Zoomed (path, small, Place (0.5, Rectangle (0, 0, 232, 168), 1, 1, true, true, whole), FullHd, 0.25, &pointer)), Text (corner)) ;
  }

  {
    // At the top of the screen, with the pointer at the pixel 200, 100: twice as large, 101 rows are cut off there
    const POINT pointer = At (508 + 200, 31 + 100) ;
    const RenderPlace top = Place (1.0, Rectangle (500, 0, 916, 264), 0, 0, false, false, whole) ;
    const RenderPlace cut = Place (2.0, Rectangle (299, 0, 1132, 388), 0, 101, false, true, whole) ;
    ZoomPath path ;
    CHECK_EQ (Text (Zoomed (path, small, top, FullHd, 2.0, &pointer)), Text (cut)) ;
    // where it is, the keys bring it back as it was
    ZoomPath stay = path ;
    CHECK_EQ (Text (Zoomed (stay, small, cut, FullHd, 1.0, NULL)), Text (Place (1.0, Rectangle (299, 0, 715, 264), 0, 0, false, false, whole))) ;
    CHECK_EQ (Text (Zoomed (stay, small, Place (1.0, Rectangle (299, 0, 715, 264), 0, 0, false, false, whole), FullHd, 2.0, NULL)), Text (cut)) ;
    // Moved to where there is room, it stays as it is until the next zoom; out and in again shows all of it, with the keys and with the
    // pointer (at the pixel 50, 75).
    RenderPlace moved = cut ;
    OffsetRect (&moved.Window, 100, 400) ;
    ZoomPath keys = path ;
    RenderPlace p = Zoomed (keys, small, moved, FullHd, 1.0, NULL) ;
    CHECK_EQ (Text (p), Text (Place (1.0, Rectangle (399, 400, 815, 664), 0, 0, false, false, whole))) ;
    CHECK_EQ (Text (Zoomed (keys, small, p, FullHd, 2.0, NULL)), Text (Place (2.0, Rectangle (399, 400, 1215, 889), 0, 0, false, false, whole))) ;
    const POINT there = At (407 + 100, 431 + 50) ;
    p = Zoomed (path, small, moved, FullHd, 1.0, &there) ;
    CHECK_EQ (Text (p), Text (Place (1.0, Rectangle (449, 375, 865, 639), 0, 0, false, false, whole))) ;
    CHECK_EQ (Text (Zoomed (path, small, p, FullHd, 2.0, &there)), Text (Place (2.0, Rectangle (399, 299, 1215, 788), 0, 0, false, false, whole))) ;
  }

  {
    // All of it is there, and the user has moved it half off the screen since: in and out again brings it back to that place
    ZoomPath path ;
    RenderPlace p = Zoomed (path, small, now, FullHd, 1.5, NULL) ;
    OffsetRect (&p.Window, 1200, 0) ;
    const RenderPlace over = p ;
    p = Zoomed (path, small, p, FullHd, 2.0, NULL) ;
    CHECK_EQ (Text (Zoomed (path, small, p, FullHd, 1.5, NULL)), Text (over)) ;
  }

  {
    // From a maximized window, where the picture is 1808 x 1017 pixels large, 56 from the left. The pointer is at 904, 508 of them: that
    // is in the picture's pixel 200, 112.
    const RECT client = { 0, 23, 1920, 1040 } ;
    const POINT pointer = At (960, 531) ;
    ZoomPath path ;
    RenderPlace part = now ;
    part.Part.Width = 100 ;
    RenderPlace p = path.Next (400, 225, part, true, client, &pointer, 4.0, FullHd) ;
    CHECK_EQ (Text (p), Text (Place (4.0, Rectangle (152, 50, 1768, 989), 0, 0, false, false, whole))) ;
    CHECK_NEAR (p.Part.Width, 400.0, 1e-9) ;
    // there is no way back to it: a zoom of the same number is that of a normal window
    path.Done (p) ;
    p = path.Next (400, 225, p, false, ClientOf (small, p, FullHd), &pointer, 1.0, FullHd) ;
    CHECK_EQ (Text (p), Text (Place (1.0, Rectangle (752, 388, 1168, 652), 0, 0, false, false, whole))) ;
  }
}

namespace
{

// what went wrong in a sweep: how often, and the first time in words
struct Faults
{
  Faults (void) : Count (0) {}

  void Add (const Size& s, const RenderRoom& room, const RenderPlace& from, const RenderPlace& to, const POINT *pointer)
  {
    if (Count++ > 0)
      return ;
    char str [600] ;
    sprintf_s (str, "%u x %u, work area %d %d %d %d, pointer %d %d; zoom %.4f: %s, part %.2f %.2f %.2f %.2f; zoom %.4f: %s", s.Width, s.Height,
               room.Work.left, room.Work.top, room.Work.right, room.Work.bottom, pointer != NULL ? pointer->x : -99999, pointer != NULL ? pointer->y : -99999,
               from.Zoom, Text (from).c_str (), to.Part.X, to.Part.Y, to.Part.Width, to.Part.Height, to.Zoom, Text (to).c_str ()) ;
    First = str ;
  }

  int                   Count ;
  std::string           First ;
} ;

struct Sweep
{
  Sweep (void) : Steps (0), Far (0), Moved (0) {}

  int                   Steps ;
  int                   Far ;                       // the pointer is not near the edges of the work area
  int                   Moved ;                     // the pixel under the pointer could not stay
  Faults                Pixel ;
  Faults                Work ;
  Faults                Whole ;
  Faults                Part ;
  Faults                Back ;
} ;

// Whether the window could lie so that the pixel is under the pointer, in one direction: with a client area of this size between Low and
// High, and scrolled as far as there is something to show, the picture's edge can be at any place between two. First and Last are the
// screen's pixels, counted from that edge, that show the pixel.
bool CanStay (int pointer, int size, int shown, int low, int high, int first, int last)
{
  return (pointer - last <= high - size && pointer - first >= low - std::max (0, shown - size)) ;
}

// The pixels of the screen that show a pixel of the picture; smaller than life, those that stand for a bit of it.
void PlacesOf (int pixel, unsigned size, int shown, int *first, int *last)
{
  if (shown >= (int) size)
  {
    *first = (int) ceil ((double) pixel * shown / size - 0.5 - 1e-9) ;
    *last = (int) ceil ((pixel + 1.0) * shown / size - 0.5 - 1e-9) - 1 ;
  }
  else
  {
    *first = (int) floor ((double) pixel * shown / size + 1e-9) ;
    *last = (int) ceil ((pixel + 1.0) * shown / size - 1e-9) - 1 ;
  }
}

// One direction of what a zoom has made: false when the pixel, the picture's own number, is not under the pointer
bool Stays (int pixel, unsigned size, int shown, int pointer, int clientFrom, int clientSize, int offset, int low, int high, bool *impossible)
{
  int first ;
  int last ;
  const int at = pointer - clientFrom + offset ;
  PlacesOf (pixel, size, shown, &first, &last) ;
  if (at >= first && at <= last)
    return (true) ;
  *impossible = !CanStay (pointer, clientSize, shown, low, high, first, last) ;
  return (*impossible) ;
}

// One direction of what is seen: the part, as much of it as the work area has room for, and no more unless Windows makes the window larger.
bool ShowsPart (unsigned size, int shown, double partFrom, double partSize, int clientFrom, int clientSize, int offset, int low, int high, int least)
{
  const int part = std::max (1, (int) floor (partSize * shown / size + 0.5)) ;
  const int from = std::min ((int) floor (partFrom * shown / size + 0.5), shown - part) ;
  if (clientSize <= least)
    return (true) ;
  return ((offset == from || (offset > from && clientFrom == low)) &&
          (offset + clientSize == from + part || (offset + clientSize < from + part && clientFrom + clientSize == high))) ;
}

// What pvrenderview.h promises of a step of the zoom, checked from the outside: the window that comes out is taken apart as Windows would
void CheckStep (Sweep& sweep, const Size& s, const RenderRoom& room, const RenderPlace& start, POINT pixel, const POINT *pointer, POINT stays, const RenderPlace& p)
{
  bool across ;
  bool down ;
  const RECT client = ClientOf (s, p, room, &across, &down) ;
  const int width = client.right - client.left ;
  const int height = client.bottom - client.top ;
  const int shownWidth = ZoomedSize (s.Width, p.Zoom) ;
  const int shownHeight = ZoomedSize (s.Height, p.Zoom) ;
  const RECT low = { room.Work.left + room.Frame.left, room.Work.top + room.Frame.top, room.Work.right - room.Frame.right - (down ? room.BarWidth : 0),
                     room.Work.bottom - room.Frame.bottom - (across ? room.BarHeight : 0) } ;

  sweep.Steps++ ;
  if (p.Window.left < room.Work.left || p.Window.top < room.Work.top || p.Window.right > room.Work.right || p.Window.bottom > room.Work.bottom)
    sweep.Work.Add (s, room, start, p, pointer) ;
  // nothing twice, nothing left out: the client area is full of picture, or all of the picture is in it; what is not has a scroll bar
  if (across != p.Across || down != p.Down || across != (width < shownWidth) || down != (height < shownHeight) || p.XOffset < 0 || p.YOffset < 0 ||
      p.XOffset > std::max (0, shownWidth - width) || p.YOffset > std::max (0, shownHeight - height))
    sweep.Whole.Add (s, room, start, p, pointer) ;
  if (!ShowsPart (s.Width, shownWidth, p.Part.X, p.Part.Width, client.left, width, p.XOffset, low.left, low.right, room.MinWidth - room.Frame.left - room.Frame.right - (down ? room.BarWidth : 0)) ||
      !ShowsPart (s.Height, shownHeight, p.Part.Y, p.Part.Height, client.top, height, p.YOffset, low.top, low.bottom, room.MinHeight - room.Frame.top - room.Frame.bottom - (across ? room.BarHeight : 0)))
    sweep.Part.Add (s, room, start, p, pointer) ;
  if (pointer != NULL)
  {
    bool impossibleX = false ;
    bool impossibleY = false ;
    const bool x = Stays (pixel.x, s.Width, shownWidth, stays.x, client.left, width, p.XOffset, low.left, low.right, &impossibleX) ;
    const bool y = Stays (pixel.y, s.Height, shownHeight, stays.y, client.top, height, p.YOffset, low.top, low.bottom, &impossibleY) ;
    // farther from the edges of the work area than the smallest window is large, there is always room
    const bool farX = stays.x >= room.Work.left + room.MinWidth + room.BarWidth && stays.x < room.Work.right - room.MinWidth - room.BarWidth ;
    const bool farY = stays.y >= room.Work.top + room.MinHeight + room.BarHeight && stays.y < room.Work.bottom - room.MinHeight - room.BarHeight ;
    if (!x || !y || (impossibleX && farX) || (impossibleY && farY))
      sweep.Pixel.Add (s, room, start, p, pointer) ;
    sweep.Far += farX && farY ;
    sweep.Moved += impossibleX || impossibleY ;
  }
}

// In to the largest zoom, out to the smallest and back to where it began, at one place of the pointer (or with the keys): every window on the
// way, and the same window whenever the same zoom comes again
void InAndOut (Sweep& sweep, const Size& s, const RenderRoom& room, const RenderPlace& start, const POINT *pointer)
{
  const RECT client = ClientOf (s, start, room) ;
  std::map<double, std::string> seen ;
  ZoomPath path ;
  RenderPlace now = start ;
  POINT pixel = { 0, 0 } ;
  POINT stays = { 0, 0 } ;

  if (pointer != NULL)
  {
    stays = At (std::max (client.left, std::min (pointer->x, client.right - 1)), std::max (client.top, std::min (pointer->y, client.bottom - 1))) ;
    ViewPixel (ScrolledView (ZoomedSize (s.Width, now.Zoom), ZoomedSize (s.Height, now.Zoom), now.XOffset, now.YOffset), s.Width, s.Height,
               At (stays.x - client.left, stays.y - client.top), &pixel) ;
  }
  seen [start.Zoom] = Text (start) ;
  for (int leg = 0 ; leg < 3 ; leg++)
  {
    for (;;)
    {
      const double zoom = NextZoom (now.Zoom, leg != 1) ;
      if (zoom == now.Zoom || (leg == 2 && now.Zoom >= start.Zoom))
        break ;
      now = Zoomed (path, s, now, room, zoom, pointer) ;
      if (seen.count (zoom) == 0)
        seen [zoom] = Text (now) ;
      else if (seen [zoom] != Text (now))
        sweep.Back.Add (s, room, start, now, pointer) ;
      if (zoom != start.Zoom)
        CheckStep (sweep, s, room, start, pixel, pointer, stays, now) ;
    }
  }
}

// Three steps in, which cut the window off where it meets the edges of the work area; then it is moved to the middle of that. Out and in again,
// with the keys or with the pointer in the middle of what is seen, shows the part, as much of it as there is room for.
void MovedAway (Sweep& sweep, const Size& s, const RenderRoom& room, const RenderPlace& start, const POINT& pointer)
{
  ZoomPath path ;
  RenderPlace now = start ;

  for (int i = 0 ; i < 3 ; i++)
    now = Zoomed (path, s, now, room, NextZoom (now.Zoom, true), &pointer) ;
  const RECT cut = now.Window ;
  OffsetRect (&now.Window, (room.Work.left + room.Work.right - cut.left - cut.right) / 2, (room.Work.top + room.Work.bottom - cut.top - cut.bottom) / 2) ;
  if (EqualRect (&now.Window, &cut))
    return ;
  const RenderPlace moved = now ;
  const RECT client = ClientOf (s, moved, room) ;
  const RenderView view = ScrolledView (ZoomedSize (s.Width, moved.Zoom), ZoomedSize (s.Height, moved.Zoom), moved.XOffset, moved.YOffset) ;
  const POINT middle = At (client.left + std::min ((int) (client.right - client.left), view.Left + view.Width) / 2,
                           client.top + std::min ((int) (client.bottom - client.top), view.Top + view.Height) / 2) ;
  POINT pixel ;
  ViewPixel (view, s.Width, s.Height, At (middle.x - client.left, middle.y - client.top), &pixel) ;
  for (const POINT *at : { (const POINT *) NULL, &middle })
  {
    ZoomPath next = path ;
    now = Zoomed (next, s, moved, room, NextZoom (moved.Zoom, false), at) ;
    now = Zoomed (next, s, now, room, moved.Zoom, at) ;
    CheckStep (sweep, s, room, moved, pixel, at, middle, now) ;
  }
}

// monitors as they stand: the main one, one of 4K at 175 percent, one to the left, one above, one with the taskbar at its left, a small one
const RenderRoom Rooms [] =
{
  { { 0, 0, 1920, 1040 }, { 8, 31, 8, 8 }, 17, 17, 136, 39 },
  { { 0, 0, 3840, 2076 }, { 13, 53, 13, 13 }, 30, 30, 234, 67 },
  { { -1920, 200, 0, 1280 }, { 8, 31, 8, 8 }, 17, 17, 136, 39 },
  { { 0, -1200, 1920, 0 }, { 9, 38, 9, 9 }, 21, 21, 170, 48 },
  { { 64, 0, 2560, 1440 }, { 8, 31, 8, 8 }, 17, 17, 136, 39 },
  { { 2560, 0, 3840, 984 }, { 8, 31, 8, 8 }, 17, 17, 136, 39 },
} ;

const Size Pictures [] = { { 400, 225 }, { 3000, 1700 }, { 6000, 2500 }, { 101, 77 }, { 33, 700 }, { 1000, 3 }, { 5000, 60 }, { 16384, 16384 }, { 1, 1 } } ;

}

// Every combination of these monitors, pictures and zooms, with windows in the middle of the monitor, in its corners and hanging over its
// edges, as large as the picture, pulled smaller by the user, and as a picture larger than the screen opens; the pointer in nine places of
// each. At every step in and out it is checked that
// - the pixel under the pointer stays there: exactly at 100% and more, below that within what one pixel of the screen stands for. Only near
//   the edges of the work area it may move, and only if no window that lies in the work area could keep it there
// - the window lies in the work area
// - nothing of the picture is shown twice or left out: what does not show can be scrolled to
// - the window shows the part it is there for, which grows and shrinks with the zoom: all of it, or as much as the screen has room for
// - the same zoom brings the same window, the first one with it
// - and one that was cut off, and then moved to the middle, comes back with all that there is room for.
TEST_GROUP (ZoomSweep)
{
  Sweep pointed ;
  Sweep keys ;
  Sweep moved ;

  for (const RenderRoom& room : Rooms)
  {
    for (const Size& s : Pictures)
    {
      for (double zoom : { 0.25, 0.43, 1.0, 1.5, 4.0 })
      {
        const int shownWidth = ZoomedSize (s.Width, zoom) ;
        const int shownHeight = ZoomedSize (s.Height, zoom) ;
        const int frameWidth = room.Frame.left + room.Frame.right ;
        const int frameHeight = room.Frame.top + room.Frame.bottom ;
        const int workWidth = room.Work.right - room.Work.left ;
        const int workHeight = room.Work.bottom - room.Work.top ;
        std::vector<RenderPlace> places ;

        // as large as the picture, as Windows and the monitor allow: in the middle, in two corners, and hanging over two edges
        const int width = std::max (room.MinWidth, shownWidth + frameWidth) ;
        const int height = std::max (room.MinHeight, shownHeight + frameHeight) ;
        const POINT corners [] = { At (room.Work.left + (workWidth - width) / 2, room.Work.top + (workHeight - height) / 2), At (room.Work.left, room.Work.top),
                                   At (room.Work.right - width, room.Work.bottom - height), At (room.Work.left - 60, room.Work.top + 90),
                                   At (room.Work.right - 130, room.Work.bottom - 120) } ;
        for (const POINT& c : corners)
          places.push_back (Opened (s, zoom, Rectangle (c.x, c.y, c.x + width, c.y + height), room)) ;
        // as a picture larger than the screen opens
        if (width > workWidth - 64 || height > workHeight - 48)
        {
          const RECT r = Rectangle (room.Work.left + 20, room.Work.top + 10, room.Work.left + 20 + std::min (width, workWidth - 64), room.Work.top + 10 + std::min (height, workHeight - 48)) ;
          places.push_back (Opened (s, zoom, r, room)) ;
        }
        // pulled smaller by the user: in both directions, in one only; scrolled to the middle and to the end
        for (int i = 0 ; i < 3 ; i++)
        {
          const int w = std::max (room.MinWidth, std::min (width, workWidth) * (i == 1 ? 10 : 4) / 10) ;
          const int h = std::max (room.MinHeight, std::min (height, workHeight) * (i == 2 ? 10 : 5) / 10) ;
          const int left = room.Work.left + (workWidth - w) * (i + 1) / 4 ;
          const int top = room.Work.top + (workHeight - h) * (3 - i) / 4 ;
          RenderPlace p = Opened (s, zoom, Rectangle (left, top, left + w, top + h), room) ;
          const RECT client = ClientOf (s, p, room) ;
          if (client.right <= client.left || client.bottom <= client.top)
            continue ;                              // (nothing is seen of the picture)
          p.XOffset = std::max (0, shownWidth - (int) (client.right - client.left)) * (i + 1) / (i == 1 ? 2 : 3) ;
          p.YOffset = std::max (0, shownHeight - (int) (client.bottom - client.top)) * (i + 1) / (i == 1 ? 2 : 3) ;
          p.Part = PartShown (s.Width, s.Height, zoom, p.XOffset, p.YOffset, client.right - client.left, client.bottom - client.top) ;
          places.push_back (p) ;
        }

        for (const RenderPlace& p : places)
        {
          const RECT client = ClientOf (s, p, room) ;
          InAndOut (keys, s, room, p, NULL) ;
          for (int i = 0 ; i < 9 ; i++)
          {
            const POINT pointer = At (client.left + (client.right - client.left - 1) * (i % 3) * 13 / 26, client.top + (client.bottom - client.top - 1) * (i / 3) * 17 / 34) ;
            // (only where the pointer can be on the window: what lies beyond the monitor or under the taskbar cannot be pointed at)
            if (PtInRect (&room.Work, pointer))
            {
              InAndOut (pointed, s, room, p, &pointer) ;
              MovedAway (moved, s, room, p, pointer) ;
            }
          }
        }
      }
    }
  }

  printf ("       %d steps with the pointer (%d of them far from the edges), %d with the keys; near the edges the pixel could not stay in %d; %d after a move\n",
          pointed.Steps, pointed.Far, keys.Steps, pointed.Moved, moved.Steps) ;
  CHECK (pointed.Far > 100000) ;
  CHECK (keys.Steps > 10000) ;
  CHECK (moved.Steps > 10000) ;
  for (int i = 0 ; i < 3 ; i++)
  {
    const Sweep& sweep = i == 0 ? pointed : i == 1 ? keys : moved ;
    CHECK_CONTEXT ("the pixel: %s", sweep.Pixel.First.c_str ()) ;
    CHECK_EQ (sweep.Pixel.Count, 0) ;
    CHECK_CONTEXT ("the work area: %s", sweep.Work.First.c_str ()) ;
    CHECK_EQ (sweep.Work.Count, 0) ;
    CHECK_CONTEXT ("twice or left out: %s", sweep.Whole.First.c_str ()) ;
    CHECK_EQ (sweep.Whole.Count, 0) ;
    CHECK_CONTEXT ("the part: %s", sweep.Part.First.c_str ()) ;
    CHECK_EQ (sweep.Part.Count, 0) ;
    CHECK_CONTEXT ("in and out: %s", sweep.Back.First.c_str ()) ;
    CHECK_EQ (sweep.Back.Count, 0) ;
  }
}

// ---- another scale of the screen ---------------------------------------------------------------------------------------

// the room on a Full HD monitor of this scale, as the program asks for it
static RenderRoom RoomAtScale (int Dpi)
{
  RenderRoom            room = FullHd ;

  WindowFrameForDpi (&room.Frame, WS_OVERLAPPEDWINDOW, Dpi) ;
  room.BarWidth = SystemMetricForDpi (SM_CXVSCROLL, Dpi) ;
  room.BarHeight = SystemMetricForDpi (SM_CYHSCROLL, Dpi) ;
  room.MinWidth = SystemMetricForDpi (SM_CXMINTRACK, Dpi) ;
  room.MinHeight = SystemMetricForDpi (SM_CYMINTRACK, Dpi) ;
  return (room) ;
}

// A window with its corner at 300, 200 that is there to show so many pixels of the screen of the picture from this place on, as the
// program makes it: Windows may make it larger, and it shows more then.
static RenderPlace WindowAtScale (const Size& Picture, double Zoom, int PartWidth, int PartHeight, int XOffset, int YOffset, const RenderRoom& Room)
{
  const int             shownWidth = ZoomedSize (Picture.Width, Zoom) ;
  const int             shownHeight = ZoomedSize (Picture.Height, Zoom) ;
  const ZoomPoint       corner = { false, { 300, 200 }, (XOffset + PartWidth / 2.0) * Picture.Width / shownWidth, (YOffset + PartHeight / 2.0) * Picture.Height / shownHeight } ;
  RenderRoom            large = Room ;

  SetRect (&large.Work, 0, 0, 16000, 16000) ;       // (so that no work area cuts it off)
  return (PlaceZoomed (Picture.Width, Picture.Height, PartShown (Picture.Width, Picture.Height, Zoom, XOffset, YOffset, PartWidth, PartHeight), Zoom, corner, large)) ;
}

// the client area of a window
static SIZE ClientOf (const RenderPlace& Place, const RenderRoom& Room)
{
  SIZE                  size ;

  size.cx = Place.Window.right - Place.Window.left - Room.Frame.left - Room.Frame.right - (Place.Down ? Room.BarWidth : 0) ;
  size.cy = Place.Window.bottom - Place.Window.top - Room.Frame.top - Room.Frame.bottom - (Place.Across ? Room.BarHeight : 0) ;
  return (size) ;
}

TEST_GROUP (ScaledPlaces)
{
  const bool            every = GetProcAddress (GetModuleHandleA ("user32.dll"), "GetSystemMetricsForDpi") != NULL ;
  const int             dpis [] = { 96, 120, 144, 168, 192, 240 } ;
  const Size            pictures [] = { { 400, 225 }, { 1500, 900 }, { 60, 40 }, { 33, 700 }, { 900, 3 }, { 1, 1 } } ;
  const double          zooms [] = { 0.25, 1.0 / 3, 1.0, 1.5, 3.0 } ;

  if (!every)
    return ;                                        // (before Windows 10 there is one scale for all monitors)

  {
    // by hand: 400 x 225 at 100%, in a window with the frame of 96 dpi and then with one that is 5 pixels wider and 22 higher at the top
    const RenderRoom to = { { 0, 0, 3840, 2076 }, { 13, 53, 13, 13 }, 30, 30, 234, 67 } ;
    const RenderPart whole = WholePart (400, 225) ;
    CHECK_EQ (Text (PlaceScaled (400, 225, Place (1.0, Rectangle (500, 300, 916, 564), 0, 0, false, false, whole), FullHd, to)),
              Text (Place (1.0, Rectangle (500, 300, 926, 591), 0, 0, false, false, whole))) ;
    // 300 x 100 pixels of it, scrolled by 20, 30: the scroll bars grow too
    const RenderPart part = PartShown (400, 225, 1.0, 20, 30, 300, 100) ;
    CHECK_EQ (Text (PlaceScaled (400, 225, Place (1.0, Rectangle (0, 0, 333, 156), 20, 30, true, true, part), FullHd, to)),
              Text (Place (1.0, Rectangle (0, 0, 356, 196), 20, 30, true, true, part))) ;
    // 60 x 40: the window is as small as Windows makes it, here 234 pixels wide and there 136, which is still more than it needs
    const RenderPart tiny = WholePart (60, 40) ;
    CHECK_EQ (Text (PlaceScaled (60, 40, Place (1.0, Rectangle (0, 0, 234, 106), 0, 0, false, false, tiny), to, FullHd)),
              Text (Place (1.0, Rectangle (0, 0, 136, 79), 0, 0, false, false, tiny))) ;
    // 200 x 40: there it is as wide as it needs to be
    const RenderPart wide = WholePart (200, 40) ;
    CHECK_EQ (Text (PlaceScaled (200, 40, Place (1.0, Rectangle (0, 0, 234, 106), 0, 0, false, false, wide), to, FullHd)),
              Text (Place (1.0, Rectangle (0, 0, 216, 79), 0, 0, false, false, wide))) ;
  }

  // from every scale to every other, for all of a picture and for parts of it
  int changed = 0 ;
  int drifted = 0 ;
  int cases = 0 ;
  std::string first ;
  for (const Size& s : pictures)
  {
    for (double zoom : zooms)
    {
      const int shownWidth = ZoomedSize (s.Width, zoom) ;
      const int shownHeight = ZoomedSize (s.Height, zoom) ;
      for (int part = 0 ; part < 4 ; part++)
      {
        const int width = (part & 1) != 0 ? shownWidth * 2 / 3 : shownWidth ;
        const int height = (part & 2) != 0 ? shownHeight * 3 / 5 : shownHeight ;
        if (width < 1 || height < 1)
          continue ;
        for (int from : dpis)
        {
          const RenderRoom a = RoomAtScale (from) ;
          const RenderPlace now = WindowAtScale (s, zoom, width, height, (shownWidth - width) / 2, shownHeight - height, a) ;
          const SIZE before = ClientOf (now, a) ;
          // (Windows can have made it larger: what it shows then beside that is not to be kept)
          const bool least = before.cx != width || before.cy != height ;
          for (int to : dpis)
          {
            const RenderRoom b = RoomAtScale (to) ;
            const RenderPlace then = PlaceScaled (s.Width, s.Height, now, a, b) ;
            const SIZE after = ClientOf (then, b) ;
            const RenderPlace back = PlaceScaled (s.Width, s.Height, then, b, a) ;
            cases++ ;
            // it shows the same pixels; one that is as small as Windows makes it, all that it is there to show
            if (then.Zoom != zoom || then.Window.left != 300 || then.Window.top != 200 || after.cx < width || after.cy < height ||
                then.Window.right - then.Window.left < b.MinWidth || then.Window.bottom - then.Window.top < b.MinHeight ||
                (then.Window.right - then.Window.left > b.MinWidth && after.cx != width) ||
                (then.Window.bottom - then.Window.top > b.MinHeight && after.cy != height) ||
                (!least && after.cx == width && after.cy == height &&
                 (then.XOffset != now.XOffset || then.YOffset != now.YOffset || then.Across != now.Across || then.Down != now.Down)))
            {
              if (changed++ == 0)
                first = Text (now) + " from " + std::to_string (from) + " to " + std::to_string (to) + ": " + Text (then) ;
            }
            // and back it is what it was
            if (Text (back) != Text (now))
            {
              if (drifted++ == 0 && first.empty ())
                first = Text (now) + " from " + std::to_string (from) + " to " + std::to_string (to) + " and back: " + Text (back) ;
            }
          }
        }
      }
    }
  }
  CHECK_CONTEXT ("%s", first.c_str ()) ;
  CHECK (cases > 3000) ;
  CHECK_EQ (changed, 0) ;
  CHECK_EQ (drifted, 0) ;
}
