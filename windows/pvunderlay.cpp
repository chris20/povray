//******************************************************************************
///
/// @file windows/pvunderlay.cpp
///
/// The render shown under the text of a pane: the parts that need no window.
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

#include "pvunderlay.h"

#include <math.h>
#include <string.h>

#include <algorithm>
#include <new>

namespace povwin
{

namespace
{

typedef unsigned long long  Wide ;

// The light of one channel of a color (0 to 255, and on beyond both), as WCAG 2 defines it for the relative luminance, and how
// fast it grows with the value.
const double  LightWeights [3] = { 0.2126, 0.7152, 0.0722 } ;   // of red, green and blue

double Light (double Value)
{
  const double c = Value / 255.0 ;
  return (c <= 0.03928 ? c / 12.92 : pow ((c + 0.055) / 1.055, 2.4)) ;
}

double LightGrowth (double Value)
{
  const double c = Value / 255.0 ;
  return ((c <= 0.03928 ? 1.0 / 12.92 : 2.4 / 1.055 * pow ((c + 0.055) / 1.055, 1.4)) / 255.0) ;
}

double LightOf (COLORREF c)
{
  return (LightWeights [0] * Light (GetRValue (c)) + LightWeights [1] * Light (GetGValue (c)) + LightWeights [2] * Light (GetBValue (c))) ;
}

// n / d rounded (the nearest, halves up), for n >= 0 and d > 0
int Rounded (Wide n, Wide d)
{
  return ((int) ((2 * n + d) / (2 * d))) ;
}

UnderlayRect Rect (int left, int top, int right, int bottom)
{
  UnderlayRect r = { left, top, right, bottom } ;
  return (r) ;
}

// One direction of the scaler: for each output pixel k, the source pixels that make it, Taps [First [k]] up to
// Taps [First [k + 1]], with whole-number weights whose sum is Denominator for every k.
struct Tap
{
  int         Index ;
  unsigned    Weight ;
} ;

struct Axis
{
  std::vector<size_t> First ;
  std::vector<Tap>    Taps ;
  unsigned            Denominator ;
} ;

void AddTap (Axis *a, int index, unsigned weight)
{
  if (weight == 0)
    return ;
  Tap t = { index, weight } ;
  a->Taps.push_back (t) ;
}

// S source pixels to N output pixels (both at least 1), as the header's rules say
void MakeAxis (int S, int N, Axis *a)
{
  a->First.assign ((size_t) N + 1, 0) ;
  a->Taps.clear () ;
  a->Taps.reserve (S > N ? (size_t) S + N : (size_t) N * 2) ;
  if (N == S)
  {
    a->Denominator = 1 ;
    for (int k = 0 ; k < N ; k++)
    {
      a->First [k] = a->Taps.size () ;
      AddTap (a, k, 1) ;
    }
  }
  else if (N < S)
  {
    // in units of 1 / N of a source pixel: source pixel i covers i * N to (i + 1) * N, output pixel k covers k * S to
    // (k + 1) * S; a weight is the length of the overlap, and they add up to S
    a->Denominator = (unsigned) S ;
    for (int k = 0 ; k < N ; k++)
    {
      a->First [k] = a->Taps.size () ;
      Wide from = (Wide) k * S ;
      Wide to = from + S ;
      for (Wide i = from / N ; i < (Wide) S && i * N < to ; i++)
      {
        Wide lo = i * N > from ? i * N : from ;
        Wide hi = (i + 1) * N < to ? (i + 1) * N : to ;
        AddTap (a, (int) i, (unsigned) (hi - lo)) ;
      }
    }
  }
  else
  {
    // t = ((2k + 1) S - N) / 2N: in units of 1 / 2N of a source pixel
    Wide unit = (Wide) 2 * N ;
    a->Denominator = (unsigned) unit ;
    for (int k = 0 ; k < N ; k++)
    {
      a->First [k] = a->Taps.size () ;
      long long t = (long long) (2 * k + 1) * S - N ;
      if (t <= 0)
        AddTap (a, 0, (unsigned) unit) ;
      else
      {
        Wide i = (Wide) t / unit ;
        Wide f = (Wide) t % unit ;
        if (i >= (Wide) S - 1)
          AddTap (a, S - 1, (unsigned) unit) ;
        else
        {
          AddTap (a, (int) i, (unsigned) (unit - f)) ;
          AddTap (a, (int) i + 1, (unsigned) f) ;
        }
      }
    }
  }
  a->First [N] = a->Taps.size () ;
}

// where a span stands along one direction of a position (0, 1, 2: at its start, in its center, at its end), from what is
// left over there
int Offset (int where, int over)
{
  return (where == 0 ? 0 : where == 1 ? over / 2 : over) ;
}

// The limits (UnderlayFindLimits, UnderlayKeepLimits). The table holds the load of a color: 1 / its limit, so that a strength
// times the load is the part of the limit that is used. The load grows evenly along every line that starts at the background's
// color, so what lies between the entries can be read from them: for a light text that never gives too little, and for a dark
// one hardly ever, and then by next to nothing.
const unsigned  LimitStep = 16 ;                    // from one entry to the next along red, green and blue: 0, 16 ... 256
const unsigned  LimitSide = 256 / LimitStep + 1 ;
const unsigned  LimitCube = LimitStep * LimitStep * LimitStep ;
const double    LoadUnit = 1024.0 ;                 // a load of 1 in the table
const unsigned  LoadShift = 3 ;                     // (what becomes of an alpha is worked out for every 8th of them)
const double    LeastLoad = 0.25 ;                  // less never matters, since no strength is above 1
const double    MostLoad = 63.0 ;                   // a limit below 1 / 63 is as good as none
const double    LimitKnee = 0.6 ;                   // up to this part of its limit a pixel is as strong as it is set
const double    DarkText = 0.1 ;                    // a dark text's distance from its background, for every 1 of contrast above 1

// The load of Color, for a text that is Lighter than its background Back and allows that Bound of light at most, or that is
// darker and needs Bound at least. From Back to Color the light is a convex function of the strength, so that Newton's steps
// come to the limit from one side: for a light text from the far end (if that is not too light, nothing before it is), for a
// dark one from Back.
double LoadOf (const double *Back, const double *Color, bool Lighter, double Bound)
{
  const double  farthest = 1.0 / LeastLoad ;
  double        strength = Lighter ? farthest : 0.0 ;

  for (int i = 0 ; i < 100 ; i++)
  {
    double over = -Bound ;
    double growth = 0.0 ;
    for (int c = 0 ; c < 3 ; c++)
    {
      const double way = Color [c] - Back [c] ;
      const double at = Back [c] + strength * way ;
      over += LightWeights [c] * Light (at) ;
      growth += LightWeights [c] * LightGrowth (at) * way ;
    }
    if (!Lighter && growth >= 0.0)                  // (from here on it only gets lighter)
      return (LeastLoad) ;
    if (over <= 0.0 || growth == 0.0)
      break ;
    const double step = over / growth ;
    strength -= step ;
    if (strength >= farthest)
      return (LeastLoad) ;
    if (fabs (step) < 1e-9)
      break ;
  }
  return (strength <= 1.0 / MostLoad ? MostLoad : 1.0 / strength) ;
}

// the part of its limit that a pixel gets which would use Load of it; Most is what the color with the smallest limit would use
double Eased (double Load, double Most)
{
  const double  over = Load - LimitKnee ;

  if (Most <= 1.0 || over <= 0.0)
    return (Load) ;
  return (LimitKnee + over / (1.0 + (1.0 / (1.0 - LimitKnee) - 1.0 / (Most - LimitKnee)) * over)) ;
}

// the load of a pixel's color (red, green, blue), from the eight entries around it, rounded up
inline unsigned LoadAt (const unsigned short *Loads, const unsigned char *Pixel)
{
  const unsigned        red = Pixel [0] ;
  const unsigned        green = Pixel [1] ;
  const unsigned        blue = Pixel [2] ;
  const unsigned        r = red % LimitStep ;
  const unsigned        g = green % LimitStep ;
  const unsigned        b = blue % LimitStep ;
  const unsigned short  *at = Loads + (red / LimitStep * LimitSide + green / LimitStep) * LimitSide + blue / LimitStep ;
  const unsigned short  *next = at + LimitSide * LimitSide ;
  const unsigned        here = (LimitStep - g) * ((LimitStep - b) * at [0] + b * at [1]) +
                               g * ((LimitStep - b) * at [LimitSide] + b * at [LimitSide + 1]) ;
  const unsigned        there = (LimitStep - g) * ((LimitStep - b) * next [0] + b * next [1]) +
                                g * ((LimitStep - b) * next [LimitSide] + b * next [LimitSide + 1]) ;
  return (((LimitStep - r) * here + r * there + LimitCube - 1) / LimitCube) ;
}

}
// end of the anonymous namespace

void UnderlayPlace (UnderlaySize Size, int Position, int PictureWidth, int PictureHeight, int AreaWidth, int AreaHeight,
                    UnderlayRect *Destination, UnderlayRect *Source)
{
  UnderlayRect          d = Rect (0, 0, 0, 0) ;
  UnderlayRect          s = Rect (0, 0, 0, 0) ;
  Wide                  pw = (Wide) PictureWidth ;
  Wide                  ph = (Wide) PictureHeight ;
  Wide                  aw = (Wide) AreaWidth ;
  Wide                  ah = (Wide) AreaHeight ;

  if (PictureWidth > 0 && PictureHeight > 0 && AreaWidth > 0 && AreaHeight > 0)
  {
    // how large the two rectangles are: the whole area and the whole picture, but for what the size makes smaller
    int dw = AreaWidth ;
    int dh = AreaHeight ;
    int sw = PictureWidth ;
    int sh = PictureHeight ;
    switch (Size)
    {
      case UnderlaySize::Fill :
           if (ah * pw >= aw * ph)
             sw = Rounded (aw * ph, ah) ;
           else
             sh = Rounded (ah * pw, aw) ;
           sw = sw < 1 ? 1 : sw > PictureWidth ? PictureWidth : sw ;
           sh = sh < 1 ? 1 : sh > PictureHeight ? PictureHeight : sh ;
           break ;

      case UnderlaySize::Actual :
           dw = sw = PictureWidth < AreaWidth ? PictureWidth : AreaWidth ;
           dh = sh = PictureHeight < AreaHeight ? PictureHeight : AreaHeight ;
           break ;

      default :
           if (ah * pw <= aw * ph)
             dw = Rounded (pw * ah, ph) ;
           else
             dh = Rounded (ph * aw, pw) ;
           dw = dw < 1 ? 1 : dw > AreaWidth ? AreaWidth : dw ;
           dh = dh < 1 ? 1 : dh > AreaHeight ? AreaHeight : dh ;
           break ;
    }
    // where they are: in each direction at most one of the two is smaller than what it stands in, so that one position
    // says it for both
    int across = Position < 0 || Position >= UnderlayPositionCount ? 1 : Position % 3 ;
    int down = Position < 0 || Position >= UnderlayPositionCount ? 1 : Position / 3 ;
    d.Left = Offset (across, AreaWidth - dw) ;
    d.Top = Offset (down, AreaHeight - dh) ;
    d.Right = d.Left + dw ;
    d.Bottom = d.Top + dh ;
    s.Left = Offset (across, PictureWidth - sw) ;
    s.Top = Offset (down, PictureHeight - sh) ;
    s.Right = s.Left + sw ;
    s.Bottom = s.Top + sh ;
  }
  if (Destination != NULL)
    *Destination = d ;
  if (Source != NULL)
    *Source = s ;
}

bool UnderlayBesideText (UnderlaySize Size, int Position)
{
  return (Size != UnderlaySize::Fill && (Position == upoTopRight || Position == upoRight || Position == upoBottomRight)) ;
}

void UnderlayScale (const unsigned char *Bits, int PictureWidth, int PictureHeight, const UnderlayRect &Source,
                    unsigned char *Out, int Width, int Height, size_t Stride, unsigned char Alpha)
{
  UnderlayScalePart (Bits, PictureWidth, PictureHeight, Source, Width, Height, Rect (0, 0, Width, Height), Out, Stride, Alpha) ;
}

void UnderlayScalePart (const unsigned char *Bits, int PictureWidth, int PictureHeight, const UnderlayRect &Source,
                        int Width, int Height, const UnderlayRect &Window, unsigned char *Out, size_t Stride,
                        unsigned char Alpha)
{
  Axis                  ax ;
  Axis                  ay ;
  size_t                rowBytes = UnderlayRowBytes (PictureWidth) ;

  if (Bits == NULL || Out == NULL || Width <= 0 || Height <= 0 || UnderlayEmpty (Source) || UnderlayEmpty (Window))
    return ;
  if (Source.Left < 0 || Source.Top < 0 || Source.Right > PictureWidth || Source.Bottom > PictureHeight)
    return ;
  if (Window.Left < 0 || Window.Top < 0 || Window.Right > Width || Window.Bottom > Height)
    return ;
  // the weights are those of the whole output, so that a pixel is the same whatever window it is worked out in; only
  // the window's rows and columns are worked out
  MakeAxis (Source.Right - Source.Left, Width, &ax) ;
  MakeAxis (Source.Bottom - Source.Top, Height, &ay) ;

  int                   columns = Window.Right - Window.Left ;
  Wide                  denominator = (Wide) ax.Denominator * ay.Denominator ;
  std::vector<unsigned> across ((size_t) columns * 3) ; // one source row, in the window's columns (weights of x only)
  std::vector<Wide>     sums ((size_t) columns * 3) ;   // one output row, before the division

  for (int k = Window.Top ; k < Window.Bottom ; k++)
  {
    std::fill (sums.begin (), sums.end (), 0) ;
    for (size_t t = ay.First [k] ; t < ay.First [k + 1] ; t++)
    {
      int y = Source.Top + ay.Taps [t].Index ;
      const unsigned char *row = Bits + (size_t) (PictureHeight - 1 - y) * rowBytes ;
      for (int j = 0 ; j < columns ; j++)
      {
        unsigned b = 0 ;
        unsigned g = 0 ;
        unsigned r = 0 ;
        for (size_t u = ax.First [Window.Left + j] ; u < ax.First [Window.Left + j + 1] ; u++)
        {
          const unsigned char *p = row + (size_t) (Source.Left + ax.Taps [u].Index) * 3 ;
          unsigned w = ax.Taps [u].Weight ;
          b += w * p [0] ;
          g += w * p [1] ;
          r += w * p [2] ;
        }
        across [j * 3] = r ;
        across [j * 3 + 1] = g ;
        across [j * 3 + 2] = b ;
      }
      Wide w = ay.Taps [t].Weight ;
      for (size_t i = 0 ; i < sums.size () ; i++)
        sums [i] += w * across [i] ;
    }
    unsigned char *out = Out + (size_t) (k - Window.Top) * Stride ;
    for (int j = 0 ; j < columns ; j++)
    {
      out [j * 4] = (unsigned char) Rounded (sums [j * 3], denominator) ;
      out [j * 4 + 1] = (unsigned char) Rounded (sums [j * 3 + 1], denominator) ;
      out [j * 4 + 2] = (unsigned char) Rounded (sums [j * 3 + 2], denominator) ;
      out [j * 4 + 3] = Alpha ;
    }
  }
}

size_t UnderlayImageBytes (int Width, int Height)
{
  const unsigned long long bytes = (unsigned long long) Width * Height * 4 ;

  if (bytes > (size_t) -1 / 2)                      // the most that one block of memory can have
    throw std::bad_alloc () ;
  return ((size_t) bytes) ;
}

bool UnderlayPrepare (UnderlayImage *Image, int ClientWidth, int ClientHeight, const UnderlayRect &Area,
                      const UnderlayRect &Place, const unsigned char *Bits, int PictureWidth, int PictureHeight,
                      UnderlaySize Size, int Position, unsigned char Alpha)
{
  UnderlayRect          area = Area ;
  UnderlayRect          d ;
  UnderlayRect          s ;

  if (Image == NULL)
    return (false) ;
  if (area.Left < 0)
    area.Left = 0 ;
  if (area.Top < 0)
    area.Top = 0 ;
  if (area.Right > ClientWidth)
    area.Right = ClientWidth ;
  if (area.Bottom > ClientHeight)
    area.Bottom = ClientHeight ;
  Image->ClientWidth = ClientWidth ;
  Image->ClientHeight = ClientHeight ;
  Image->Area = Area ;
  Image->Place = Place ;
  Image->Size = Size ;
  Image->Position = Position ;
  Image->Placed = Rect (0, 0, 0, 0) ;
  Image->Picture = Rect (0, 0, 0, 0) ;
  Image->Pixels.clear () ;
  if (Bits == NULL || UnderlayEmpty (Place))
    return (false) ;
  // where the picture is: in its place, whatever of the place this window covers
  UnderlayPlace (Size, Position, PictureWidth, PictureHeight, Place.Right - Place.Left, Place.Bottom - Place.Top, &d, &s) ;
  if (UnderlayEmpty (d) || UnderlayEmpty (s))
    return (false) ;
  const UnderlayRect placed = Rect (Place.Left + d.Left, Place.Top + d.Top, Place.Left + d.Right, Place.Top + d.Bottom) ;
  Image->Placed = placed ;
  // the part of it this window shows
  const UnderlayRect part = Rect (placed.Left > area.Left ? placed.Left : area.Left, placed.Top > area.Top ? placed.Top : area.Top,
                                  placed.Right < area.Right ? placed.Right : area.Right,
                                  placed.Bottom < area.Bottom ? placed.Bottom : area.Bottom) ;
  if (UnderlayEmpty (area) || UnderlayEmpty (part))
    return (false) ;
  int w = part.Right - part.Left ;
  int h = part.Bottom - part.Top ;
  try
  {
    Image->Pixels.resize (UnderlayImageBytes (w, h)) ;
    UnderlayScalePart (Bits, PictureWidth, PictureHeight, s, d.Right - d.Left, d.Bottom - d.Top,
                       Rect (part.Left - placed.Left, part.Top - placed.Top, part.Right - placed.Left, part.Bottom - placed.Top),
                       &Image->Pixels [0], (size_t) w * 4, Alpha) ;
  }
  catch (std::bad_alloc&)
  {
    // (tried again when it is asked for the next time)
    std::vector<unsigned char> ().swap (Image->Pixels) ;
    Image->Position = -1 ;
    return (false) ;
  }
  Image->Picture = part ;
  return (true) ;
}

bool UnderlayPreparedFor (const UnderlayImage &Image, int ClientWidth, int ClientHeight, const UnderlayRect &Area,
                          const UnderlayRect &Place, UnderlaySize Size, int Position)
{
  return (Image.Position >= 0 && Image.Position == Position && Image.Size == Size && Image.ClientWidth == ClientWidth &&
          Image.ClientHeight == ClientHeight && UnderlaySameRect (Image.Area, Area) && UnderlaySameRect (Image.Place, Place)) ;
}

void UnderlaySetAlpha (UnderlayImage *Image, unsigned char Alpha)
{
  if (Image == NULL)
    return ;
  for (size_t i = 3 ; i < Image->Pixels.size () ; i += 4)
    Image->Pixels [i] = Alpha ;
}

void UnderlayRowsAdd (UnderlayRows *Rows, int Top, int Bottom)
{
  if (Rows == NULL || Bottom <= Top)
    return ;
  if (Rows->Count < 0 || Rows->Count > UnderlayRowCapacity)
    Rows->Count = 0 ;
  // The new range takes in every range it overlaps or touches. One pass is enough: the ranges neither overlap nor
  // touch one another, so taking one in cannot make the new range reach another it did not reach before.
  UnderlayRowRange      kept [UnderlayRowCapacity + 1] = {} ;
  int                   n = 0 ;
  for (int i = 0 ; i < Rows->Count ; i++)
  {
    const UnderlayRowRange &r = Rows->Ranges [i] ;
    if (Top <= r.Bottom && r.Top <= Bottom)
    {
      if (r.Top < Top)
        Top = r.Top ;
      if (r.Bottom > Bottom)
        Bottom = r.Bottom ;
    }
    else
      kept [n++] = r ;
  }
  // the new range in its place among the others, by its top
  int at = n ;
  while (at > 0 && kept [at - 1].Top > Top)
    at-- ;
  for (int i = n ; i > at ; i--)
    kept [i] = kept [i - 1] ;
  kept [at].Top = Top ;
  kept [at].Bottom = Bottom ;
  n++ ;
  if (n > UnderlayRowCapacity)
  {
    // the two neighbors with the smallest gap become one (the uppermost pair among equals)
    int best = 0 ;
    for (int i = 1 ; i + 1 < n ; i++)
      if (kept [i + 1].Top - kept [i].Bottom < kept [best + 1].Top - kept [best].Bottom)
        best = i ;
    kept [best].Bottom = kept [best + 1].Bottom ;
    for (int i = best + 1 ; i + 1 < n ; i++)
      kept [i] = kept [i + 1] ;
    n-- ;
  }
  for (int i = 0 ; i < n ; i++)
    Rows->Ranges [i] = kept [i] ;
  Rows->Count = n ;
}

bool UnderlaySameRows (const UnderlayRows &a, const UnderlayRows &b)
{
  if (a.Count != b.Count)
    return (false) ;
  for (int i = 0 ; i < a.Count ; i++)
    if (a.Ranges [i].Top != b.Ranges [i].Top || a.Ranges [i].Bottom != b.Ranges [i].Bottom)
      return (false) ;
  return (true) ;
}

bool UnderlayRowFactor (const UnderlayRows *Rows, int Fade, int Line, int Y, unsigned long long *Numerator,
                        unsigned long long *Denominator)
{
  if (Rows == NULL || Rows->Count <= 0 || Line <= 0)
    return (false) ;
  if (Fade < 0)
    Fade = 0 ;
  Wide line = (Wide) (Line > 100 ? 100 : Line) ;
  // the distance from the nearest range; beyond the fade it does not matter how far
  long long d = (long long) Fade + 1 ;
  int count = Rows->Count > UnderlayRowCapacity ? UnderlayRowCapacity : Rows->Count ;
  for (int i = 0 ; i < count && d > 0 ; i++)
  {
    const UnderlayRowRange &r = Rows->Ranges [i] ;
    long long here = Y < r.Top ? (long long) r.Top - Y : Y >= r.Bottom ? (long long) Y - r.Bottom + 1 : 0 ;
    if (here < d)
      d = here ;
  }
  if (d > Fade)
    return (false) ;
  Wide n = (Wide) Fade + 1 ;
  Wide cube = n * n * n ;
  Wide dd = (Wide) d ;
  // n^3 - d^2 (3 n - 2 d) is never negative for d <= n: it is n^3 (1 - s) with s from 0 to 1
  Wide rest = cube - dd * dd * (3 * n - 2 * dd) ;
  Wide m = 100 * cube ;
  Wide num = m - line * rest ;
  if (num == m)
    return (false) ;
  if (Numerator != NULL)
    *Numerator = num ;
  if (Denominator != NULL)
    *Denominator = m ;
  return (true) ;
}

bool UnderlayCopyRows (const UnderlayImage &Image, const UnderlayRect &Window, unsigned char *Out,
                       const UnderlayRows *Rows, int Fade, int Line)
{
  const UnderlayRect    &p = Image.Picture ;

  if (Out == NULL || UnderlayEmpty (Window) || UnderlayEmpty (p) || Image.Pixels.empty ())
    return (false) ;
  UnderlayRect i = Rect (Window.Left > p.Left ? Window.Left : p.Left, Window.Top > p.Top ? Window.Top : p.Top,
                         Window.Right < p.Right ? Window.Right : p.Right, Window.Bottom < p.Bottom ? Window.Bottom : p.Bottom) ;
  if (UnderlayEmpty (i))
    return (false) ;
  size_t pictureWidth = (size_t) (p.Right - p.Left) ;
  size_t windowWidth = (size_t) (Window.Right - Window.Left) ;
  size_t bytes = (size_t) (i.Right - i.Left) * 4 ;
  bool held = Rows != NULL && Rows->Count > 0 && Line > 0 ;
  Wide tableN = 0 ;
  Wide tableM = 0 ;
  unsigned char table [256] ;
  for (int y = i.Top ; y < i.Bottom ; y++)
  {
    unsigned char *to = Out + ((size_t) (y - Window.Top) * windowWidth + (i.Left - Window.Left)) * 4 ;
    const unsigned char *from = &Image.Pixels [((size_t) (y - p.Top) * pictureWidth + (i.Left - p.Left)) * 4] ;
    Wide num ;
    Wide den ;
    if (!held || !UnderlayRowFactor (Rows, Fade, Line, y, &num, &den))
    {
      memcpy (to, from, bytes) ;
      continue ;
    }
    // every alpha of the row through one table (the image's alpha differs from pixel to pixel beside the text)
    if (num != tableN || den != tableM)
    {
      for (int a = 0 ; a < 256 ; a++)
        table [a] = (unsigned char) Rounded ((Wide) a * num, den) ;
      tableN = num ;
      tableM = den ;
    }
    memcpy (to, from, bytes) ;
    for (size_t k = 3 ; k < bytes ; k += 4)
      to [k] = table [from [k]] ;
  }
  return (true) ;
}

int UnderlayAlpha (int Strength)
{
  if (Strength < 0)
    Strength = 0 ;
  if (Strength > 100)
    Strength = 100 ;
  return (Rounded ((Wide) 255 * Strength, 100)) ;
}

void UnderlayColumnAlphas (int Strength, int Width, int Edge, bool Strong, unsigned char *Alphas)
{
  Wide                  p [5] ;                     // the points: positions in thousandths of a column ...
  Wide                  s [5] ;                     // ... and strengths in hundredths of a percent
  int                   n ;

  if (Alphas == NULL || Width < 1)
    return ;
  Wide a = (Wide) (Strength < 0 ? 0 : Strength > 100 ? 100 : Strength) ;
  Wide w = (Wide) Width ;
  Wide e = Edge <= 0 ? 0 : (Wide) Edge * 1000 ;
  if (e < 160 * w)
    e = 160 * w ;
  if (e > 1000 * w)
    e = 1000 * w ;
  p [0] = 0 ;
  s [0] = 14 * a ;
  p [1] = 160 * w ;
  s [1] = 100 * a ;
  p [2] = e ;
  s [2] = 100 * a ;
  if (Strong && e < 970 * w)
  {
    p [3] = e + 250 * w < 999 * w ? e + 250 * w : 999 * w ;
    s [3] = 290 * a < 10000 ? 290 * a : 10000 ;
    p [4] = 1000 * w ;
    s [4] = 330 * a < 10000 ? 330 * a : 10000 ;
    n = 5 ;
  }
  else
  {
    p [3] = 1000 * w ;
    s [3] = 100 * a ;
    n = 4 ;
  }
  for (int j = 0 ; j < Width ; j++)
  {
    Wide at = (Wide) j * 1000 ;
    int k = 1 ;
    while (k < n - 1 && (p [k] <= p [k - 1] || at > p [k]))
      k++ ;
    Wide span = p [k] - p [k - 1] ;
    // the strengths never fall from one point to the next, so the sum is never negative
    Alphas [j] = (unsigned char) Rounded (255 * (s [k - 1] * span + (s [k] - s [k - 1]) * (at - p [k - 1])), 10000 * span) ;
  }
}

void UnderlayFadeColumns (UnderlayImage *Image, int Strength, int Edge, bool Strong)
{
  if (Image == NULL || UnderlayEmpty (Image->Picture) || UnderlayEmpty (Image->Placed) || Image->Pixels.empty ())
    return ;
  int w = Image->Picture.Right - Image->Picture.Left ;
  int h = Image->Picture.Bottom - Image->Picture.Top ;
  // the columns held, among those of the whole placed picture
  int whole = Image->Placed.Right - Image->Placed.Left ;
  int first = Image->Picture.Left - Image->Placed.Left ;
  if (Image->Pixels.size () < (size_t) w * h * 4 || first < 0 || first + w > whole)
    return ;
  std::vector<unsigned char> alphas ((size_t) whole) ;
  UnderlayColumnAlphas (Strength, whole, Edge - Image->Placed.Left, Strong, &alphas [0]) ;
  for (int y = 0 ; y < h ; y++)
  {
    unsigned char *row = &Image->Pixels [(size_t) y * w * 4] ;
    for (int x = 0 ; x < w ; x++)
      row [x * 4 + 3] = alphas [first + x] ;
  }
}

void UnderlayFindLimits (UnderlayLimits *Limits, COLORREF Text, COLORREF Back, double MinContrast)
{
  if (Limits == NULL || (Limits->Text == Text && Limits->Back == Back && Limits->MinContrast == MinContrast))
    return ;
  const double          text = LightOf (Text) + 0.05 ;
  const double          back = LightOf (Back) + 0.05 ;
  const double          own = text > back ? text / back : back / text ;
  const double          wanted = own < MinContrast ? own : MinContrast ;
  Limits->Text = Text ;
  Limits->Back = Back ;
  Limits->MinContrast = MinContrast ;
  Limits->Lighter = text > back ;
  Limits->Loads.clear () ;
  Limits->Most = 0 ;
  if (wanted <= 1.0)
    return ;
  // (for a dark text: text * wanted is text + (wanted - 1) text, and a text that has less light than DarkText counts as if it had that much)
  const double          above = text + (wanted - 1.0) * (text > DarkText ? text : DarkText) ;
  const double          bound = (Limits->Lighter ? text / wanted : above < back ? above : back) - 0.05 ;
  const double          from [3] = { (double) GetRValue (Back), (double) GetGValue (Back), (double) GetBValue (Back) } ;
  Limits->Loads.reserve (LimitSide * LimitSide * LimitSide) ;
  for (unsigned r = 0 ; r < LimitSide ; r++)
    for (unsigned g = 0 ; g < LimitSide ; g++)
      for (unsigned b = 0 ; b < LimitSide ; b++)
      {
        const double color [3] = { (double) (r * LimitStep), (double) (g * LimitStep), (double) (b * LimitStep) } ;
        const unsigned load = (unsigned) ceil (LoadOf (from, color, Limits->Lighter, bound) * LoadUnit) ;
        Limits->Loads.push_back ((unsigned short) load) ;
        if (load > Limits->Most)
          Limits->Most = load ;
      }
}

size_t UnderlayKeepLimits (UnderlayImage *Image, const UnderlayLimits &Limits, int AtText)
{
  if (Image == NULL || UnderlayEmpty (Image->Picture) || Limits.Loads.size () != LimitSide * LimitSide * LimitSide)
    return (0) ;
  const unsigned        text = (unsigned) (AtText < 0 ? 0 : AtText > 255 ? 255 : AtText) ;
  const size_t          width = (size_t) (Image->Picture.Right - Image->Picture.Left) ;
  const size_t          size = Image->Pixels.size () / 4 ;
  unsigned              strongest = 0 ;
  size_t                weaker = 0 ;
  // nothing to do when no color can come up to its limit (the alphas differ only from column to column)
  for (size_t x = 0 ; x < width && x < size ; x++)
    if (Image->Pixels [x * 4 + 3] > strongest)
      strongest = Image->Pixels [x * 4 + 3] ;
  if ((strongest < text ? strongest : text) * Limits.Most <= 255 * LoadUnit)
    return (0) ;

  // what becomes of an alpha for each load: a row for each alpha, made when it first comes up
  const size_t          loads = (Limits.Most >> LoadShift) + 2 ;
  std::vector<unsigned char> rows (256 * loads) ;
  bool                  made [256] = { false } ;
  unsigned char         *pixel = &Image->Pixels [0] ;
  for (size_t i = 0 ; i < size ; i++, pixel += 4)
  {
    const unsigned      alpha = pixel [3] ;
    unsigned char       *row = &rows [alpha * loads] ;
    if (!made [alpha])
    {
      const double      strength = (alpha < text ? alpha : text) / 255.0 ;
      // right of the text: how much of its loss a pixel gets back
      const double      back = alpha > text ? (double) (alpha - text) / (255 - text) : 0.0 ;
      for (size_t k = 0 ; k < loads ; k++)
      {
        const double    load = strength * (double) (k << LoadShift) / LoadUnit ;
        const double    part = load > 0.0 ? Eased (load, strength * Limits.Most / LoadUnit) / load : 1.0 ;
        row [k] = (unsigned char) (alpha * (part + (1.0 - part) * back) + 1e-6) ;
      }
      made [alpha] = true ;
    }
    pixel [3] = row [(LoadAt (&Limits.Loads [0], pixel) + (1 << LoadShift) - 1) >> LoadShift] ;
    weaker += pixel [3] * 8u < alpha * 7 ;
  }
  return (weaker) ;
}

void UnderlayTallerClient (const UnderlayBars &Bars, int Room, int *Width, int *Height)
{
  int                   w = Bars.ClientWidth ;
  int                   h = Bars.ClientHeight + (Room > 0 ? Room : 0) ;

  if (Room > 0 && Bars.LineHeight > 0)
  {
    // what there is to share, with no bar; then the bars that are needed, each for the client area as it then stands
    // (a bar once on stays on: it only ever takes room from the other)
    int fullWidth = Bars.ClientWidth + (Bars.VShown ? Bars.VWidth : 0) ;
    int fullHeight = Bars.ClientHeight + (Bars.HShown ? Bars.HHeight : 0) + Room ;
    bool vertical = false ;
    bool horizontal = false ;
    for (int round = 0 ; round < 3 ; round++)
    {
      w = fullWidth - (vertical ? Bars.VWidth : 0) ;
      h = fullHeight - (horizontal ? Bars.HHeight : 0) ;
      bool v = vertical || (Bars.VAllowed && Bars.Lines > (long long) ((h > 0 ? h : 0) / Bars.LineHeight)) ;
      bool z = horizontal || (Bars.HAllowed && Bars.ScrollWidth >= w - Bars.Margins) ;
      if (v == vertical && z == horizontal)
        break ;
      vertical = v ;
      horizontal = z ;
    }
    w = fullWidth - (vertical ? Bars.VWidth : 0) ;
    h = fullHeight - (horizontal ? Bars.HHeight : 0) ;
  }
  if (Width != NULL)
    *Width = w ;
  if (Height != NULL)
    *Height = h ;
}

void UnderlayWidestLines (const char *Text, size_t Length, int TabWidth, bool Utf8, size_t Count,
                          std::vector<UnderlayLineColumns> *Lines)
{
  if (Lines == NULL)
    return ;
  Lines->clear () ;
  if (Count == 0)
    return ;
  size_t tab = TabWidth < 1 ? 1 : (size_t) TabWidth ;
  size_t line = 0 ;
  size_t columns = 0 ;
  // once Count lines are kept, a line comes in only with more columns than the last of them
  for (size_t i = 0 ; ; i++)
  {
    bool end = i >= Length || Text == NULL ;
    unsigned char c = end ? 0 : (unsigned char) Text [i] ;
    if (end || c == '\r' || c == '\n')
    {
      if (Lines->size () < Count || columns > Lines->back ().Columns)
      {
        UnderlayLineColumns l = { line, columns } ;
        // after the last one with at least as many columns (an earlier line stays before an equal later one)
        size_t at = Lines->size () ;
        while (at > 0 && (*Lines) [at - 1].Columns < columns)
          at-- ;
        Lines->insert (Lines->begin () + at, l) ;
        if (Lines->size () > Count)
          Lines->pop_back () ;
      }
      if (end)
        break ;
      if (c == '\r' && i + 1 < Length && Text [i + 1] == '\n')
        i++ ;
      line++ ;
      columns = 0 ;
      continue ;
    }
    if (c == '\t')
      columns = (columns / tab + 1) * tab ;
    else if (!Utf8 || c < 0x80 || c > 0xBF)
      columns++ ;
  }
}

unsigned UnderlayPause (unsigned Took)
{
  const unsigned Shortest = 200 ;
  const unsigned Longest = 60000 ;
  const unsigned Noticed = 100 ;

  if (Took > Longest)
    return (Longest) ;
  const unsigned pause = Took * (Took > Noticed ? 30 : 10) ;
  return (pause < Shortest ? Shortest : pause > Longest ? Longest : pause) ;
}

UnderlaySettings UnderlayDefaults (void)
{
  UnderlaySettings s = { upBoth, 75, (int) UnderlaySize::Fit, upoRight, 75, 30, 0, 2 } ;
  return (s) ;
}

UnderlaySettings UnderlayChecked (const UnderlaySettings &s)
{
  UnderlaySettings d = UnderlayDefaults () ;
  UnderlaySettings r = s ;

  if (r.Panes < upOff || r.Panes > upBoth)
    r.Panes = d.Panes ;
  if (r.Strength < 0 || r.Strength > 100)
    r.Strength = d.Strength ;
  if (r.Size < (int) UnderlaySize::Fit || r.Size > (int) UnderlaySize::Actual)
    r.Size = d.Size ;
  if (r.Position < 0 || r.Position >= UnderlayPositionCount)
    r.Position = d.Position ;
  if (r.Line < 0 || r.Line > 100)
    r.Line = d.Line ;
  if (r.MinContrast < 10 || r.MinContrast > 210)
    r.MinContrast = d.MinContrast ;
  if (r.HideRenderWindow != 0 && r.HideRenderWindow != 1)
    r.HideRenderWindow = d.HideRenderWindow ;
  if (r.LineFade < 0 || r.LineFade > 10)
    r.LineFade = d.LineFade ;
  return (r) ;
}

// the settings' keys in the order of UnderlaySettings' members, then the one that is only read
const char * const UnderlayKeyNames [] =
{
  "Underlay", "UnderlayStrength", "UnderlaySize", "UnderlayPosition", "UnderlayLine", "UnderlayMinContrast",
  "UnderlayHideRenderWindow", "UnderlayLineFade", "UnderlayPlacement", NULL
} ;

namespace
{

int UnderlaySettings::* const KeyMembers [] =
{
  &UnderlaySettings::Panes, &UnderlaySettings::Strength, &UnderlaySettings::Size, &UnderlaySettings::Position,
  &UnderlaySettings::Line, &UnderlaySettings::MinContrast, &UnderlaySettings::HideRenderWindow, &UnderlaySettings::LineFade
} ;
const int KeyMemberCount = sizeof (KeyMembers) / sizeof (KeyMembers [0]) ;

}
// end of the anonymous namespace

UnderlaySettings UnderlayFromKeys (const UnderlayKeys &Keys)
{
  UnderlaySettings s = UnderlayDefaults () ;

  for (int i = 0 ; i < KeyMemberCount ; i++)
  {
    UnderlayKeys::const_iterator key = Keys.find (UnderlayKeyNames [i]) ;
    if (key != Keys.end ())
      s.*KeyMembers [i] = key->second ;
  }
  UnderlayKeys::const_iterator placement = Keys.find ("UnderlayPlacement") ;
  if (placement != Keys.end () && Keys.count ("UnderlaySize") == 0 && Keys.count ("UnderlayPosition") == 0)
  {
    switch (placement->second)
    {
      case 0 :
           s.Position = upoMiddle ;
           break ;

      case 1 :
           s.Size = (int) UnderlaySize::Fill ;
           s.Position = upoMiddle ;
           break ;

      case 2 :
           s.Size = (int) UnderlaySize::Actual ;
           s.Position = upoMiddle ;
           break ;

      case 3 :
           s.Position = upoRight ;
           break ;
    }
  }
  return (UnderlayChecked (s)) ;
}

UnderlayKeys UnderlayChangedKeys (const UnderlaySettings &Old, const UnderlaySettings &New)
{
  UnderlayKeys keys ;

  for (int i = 0 ; i < KeyMemberCount ; i++)
    if (Old.*KeyMembers [i] != New.*KeyMembers [i])
      keys [UnderlayKeyNames [i]] = New.*KeyMembers [i] ;
  if (Old.Size != New.Size || Old.Position != New.Position)
  {
    keys ["UnderlaySize"] = New.Size ;
    keys ["UnderlayPosition"] = New.Position ;
  }
  return (keys) ;
}

bool UnderlaySameSettings (const UnderlaySettings &a, const UnderlaySettings &b)
{
  return (UnderlayChangedKeys (a, b).empty ()) ;
}

std::string UnderlaySightText (const UnderlaySight &Sight)
{
  if (Sight.HighContrast)
    return ("Not shown while Windows high contrast is on.") ;
  if (!Sight.Chosen)
    return (std::string ()) ;
  if (!Sight.Picture)
    return ("No picture yet. Render a scene, and its picture appears here.") ;
  if (Sight.FileOutside)
    return ("The file in view is not part of the last render, so it shows no picture.") ;
  if (Sight.Dimmed && Sight.Lightened)
    return ("Bright and dark parts of the picture are weaker, to protect the text's contrast.") ;
  if (Sight.Dimmed)
    return ("Bright parts of the picture are dimmed, to protect the text's contrast.") ;
  if (Sight.Lightened)
    return ("Dark parts of the picture are lightened, to protect the text's contrast.") ;
  return (std::string ()) ;
}

bool UnderlayKeyOfProgram (UINT Key, bool Ctrl)
{
  return (Ctrl || (Key >= VK_F1 && Key <= VK_F24)) ;
}

UnderlayWindowStep UnderlayRenderWindowStep (const UnderlaySettings &Old, const UnderlaySettings &New, bool OnShow, bool Visible,
                                             bool KeptBack)
{
  bool before = Old.HideRenderWindow != 0 && Old.Panes != upOff ;
  bool after = New.HideRenderWindow != 0 && New.Panes != upOff ;

  if (Old.Panes == New.Panes && Old.HideRenderWindow == New.HideRenderWindow)
    return (uwsNone) ;
  if (KeptBack)
    return (after && (OnShow || Visible) ? uwsNone : uwsShow) ;
  return (Visible && after && !before && OnShow ? uwsHide : uwsNone) ;
}

int UnderlayPositionMoved (int Position, UINT Key)
{
  switch (Key)
  {
    case VK_LEFT :
         return (Position % 3 > 0 ? Position - 1 : Position) ;

    case VK_RIGHT :
         return (Position % 3 < 2 ? Position + 1 : Position) ;

    case VK_UP :
         return (Position >= 3 ? Position - 3 : Position) ;

    case VK_DOWN :
         return (Position < 6 ? Position + 3 : Position) ;
  }
  return (Position) ;
}

const char *UnderlayPositionName (int Position)
{
  static const char     *names [UnderlayPositionCount] =
  {
    "Top left", "Top center", "Top right", "Middle left", "Middle", "Middle right", "Bottom left", "Bottom center", "Bottom right"
  } ;

  return (Position >= 0 && Position < UnderlayPositionCount ? names [Position] : "") ;
}

RECT UnderlayPositionMark (int Position, const RECT &Inside, int Side)
{
  RECT r ;

  r.left = Inside.left + Offset (Position % 3, Inside.right - Inside.left - Side) ;
  r.top = Inside.top + Offset (Position / 3, Inside.bottom - Inside.top - Side) ;
  r.right = r.left + Side ;
  r.bottom = r.top + Side ;
  return (r) ;
}

RECT UnderlayWindowFirst (const RECT &Text, int Position, int Width, int Height, int Margin)
{
  RECT r ;

  r.left = Position % 3 == 2 ? Text.left + Margin : Text.right - Margin - Width ;
  r.top = Text.top + Margin ;
  r.right = r.left + Width ;
  r.bottom = r.top + Height ;
  return (r) ;
}

bool UnderlayWindowInside (RECT *Where, const RECT &Work)
{
  if (Where == NULL)
    return (false) ;
  RECT r = *Where ;
  // (a place that was written into the settings file by hand may end past the highest number: its size is right all the same)
  LONG width = (LONG) ((ULONG) r.right - (ULONG) r.left) ;
  LONG height = (LONG) ((ULONG) r.bottom - (ULONG) r.top) ;
  if (r.left > Work.right - width)
    r.left = Work.right - width ;
  if (r.left < Work.left)
    r.left = Work.left ;
  if (r.top > Work.bottom - height)
    r.top = Work.bottom - height ;
  if (r.top < Work.top)
    r.top = Work.top ;
  r.right = r.left + width ;
  r.bottom = r.top + height ;
  bool moved = r.left != Where->left || r.top != Where->top ;
  *Where = r ;
  return (moved) ;
}

std::string UnderlayKeyText (const char *LongName)
{
  if (LongName == NULL)
    return (std::string ()) ;
  std::vector<char> text (LongName, LongName + strlen (LongName) + 1) ;
  _strlwr (&text [0]) ;
  return (std::string (&text [0])) ;
}

std::string UnderlayFileKey (const char *Name)
{
  char                  full [_MAX_PATH] ;
  char                  longName [_MAX_PATH] ;
  char                  *filePart = NULL ;

  if (Name == NULL || *Name == '\0')
    return (std::string ()) ;
  DWORD n = GetFullPathNameA (Name, sizeof (full), full, &filePart) ;
  if (n == 0 || n > sizeof (full) || filePart == NULL || filePart == full)
    return (std::string ()) ;
  n = GetLongPathNameA (full, longName, sizeof (longName)) ;
  if (n == 0 || n >= sizeof (longName))
    return (std::string ()) ;
  return (UnderlayKeyText (longName)) ;
}

bool UnderlayJobHas (const UnderlayJob &Job, const std::set<std::string> &ReadFiles, const std::string &Key)
{
  if (Job.Id == 0 || Key.empty ())
    return (false) ;
  return (Key == Job.Main || ReadFiles.count (Key) != 0) ;
}

bool UnderlayOwnerHas (const UnderlayOwner &Owner, const std::string &Key)
{
  if (!Owner.Valid || Key.empty ())
    return (false) ;
  return (Key == Owner.Main || (Owner.ReadKnown && Owner.Read.count (Key) != 0)) ;
}

bool UnderlayOwnerEarlier (const UnderlayOwner &Owner)
{
  for (std::set<std::string>::const_iterator i = Owner.Changed.begin () ; i != Owner.Changed.end () ; ++i)
    if (UnderlayOwnerHas (Owner, *i))
      return (true) ;
  return (false) ;
}

bool UnderlayOwnerWantsReadFiles (const UnderlayOwner &Owner, unsigned Generation, const UnderlayJob &Job)
{
  if (Job.Id == 0)
    return (false) ;
  if (!Owner.Valid || Generation != Owner.Generation)
    return (true) ;
  return (Owner.Job == Job.Id && Job.Running) ;
}

bool UnderlayOwnerFollow (UnderlayOwner *Owner, unsigned Generation, const UnderlayJob &Job,
                          const std::set<std::string> *ReadFiles)
{
  if (Owner == NULL)
    return (false) ;
  if (!Owner->Valid || Generation != Owner->Generation)
  {
    Owner->Valid = true ;
    Owner->Generation = Generation ;
    Owner->Job = Job.Id ;
    Owner->Main = Job.Main ;
    Owner->Changed = Job.Changed ;
    Owner->ReadKnown = Job.Id != 0 && ReadFiles != NULL ;
    if (Owner->ReadKnown)
      Owner->Read = *ReadFiles ;
    else
      Owner->Read.clear () ;
    return (true) ;
  }
  if (Job.Id == 0 || Owner->Job != Job.Id || !Job.Running || ReadFiles == NULL)
    return (false) ;
  if (Owner->ReadKnown && Owner->Read == *ReadFiles)
    return (false) ;
  Owner->Read = *ReadFiles ;
  Owner->ReadKnown = true ;
  return (true) ;
}

void UnderlayTextChanged (UnderlayJob *Job, UnderlayOwner *Owner, const std::string &Key)
{
  if (Key.empty ())
    return ;
  if (Job != NULL && Job->Id != 0)
    Job->Changed.insert (Key) ;
  if (Owner != NULL && Owner->Valid)
    Owner->Changed.insert (Key) ;
}

}
// end of namespace povwin
