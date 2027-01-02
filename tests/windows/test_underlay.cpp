//******************************************************************************
///
/// @file tests/windows/test_underlay.cpp
///
/// Tests of the render shown under the text of a pane (windows/pvunderlay.cpp).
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

#include <limits.h>
#include <math.h>
#include <stdlib.h>

#include <algorithm>
#include <map>
#include <new>
#include <set>
#include <string>
#include <vector>

#include "Scintilla.h"
#include "pvunderlaygui.h"

#include "check.h"

using namespace povwin ;

namespace
{

// Every expected value below is worked out by hand from the rules in pvunderlay.h; the comment beside a case shows
// the working.

UnderlayRect R (int left, int top, int right, int bottom)
{
  UnderlayRect r = { left, top, right, bottom } ;
  return (r) ;
}

bool Same (const UnderlayRect &a, const UnderlayRect &b)
{
  return (a.Left == b.Left && a.Top == b.Top && a.Right == b.Right && a.Bottom == b.Bottom) ;
}

// a rectangle as text for a failure's message
std::string Show (const UnderlayRect &r)
{
  char buffer [80] ;
  snprintf (buffer, sizeof (buffer), "(%d, %d, %d, %d)", r.Left, r.Top, r.Right, r.Bottom) ;
  return (buffer) ;
}

// A picture in the render window's bitmap format, from pixels given as red, green, blue, rows from the top: three
// bytes a pixel in the order blue, green, red, rows from the bottom, each row padded to four bytes. The padding is
// filled with 0xAB, which no expected value uses, so that a scaler reading it shows.
struct Picture
{
  int                         Width ;
  int                         Height ;
  std::vector<unsigned char>  Bits ;

  Picture (int w, int h, const unsigned char *rgb) : Width (w), Height (h)
  {
    size_t row = ((size_t) w * 3 + 3) & ~(size_t) 3 ;
    Bits.assign (row * h, 0xAB) ;
    for (int y = 0 ; y < h ; y++)
      for (int x = 0 ; x < w ; x++)
      {
        const unsigned char *p = rgb + ((size_t) y * w + x) * 3 ;
        unsigned char *q = &Bits [(size_t) (h - 1 - y) * row + (size_t) x * 3] ;
        q [0] = p [2] ;
        q [1] = p [1] ;
        q [2] = p [0] ;
      }
  }
} ;

//------------------------------------------------------------------------------------------------------------------------
// Placement

struct PlaceCase
{
  const char        *Name ;
  UnderlaySize      Size ;
  int               Position ;
  int               PictureWidth ;
  int               PictureHeight ;
  int               AreaWidth ;
  int               AreaHeight ;
  UnderlayRect      Destination ;
  UnderlayRect      Source ;
} ;

TEST_GROUP (UnderlayPlacement)
{
  static const PlaceCase cases [] =
  {
    // Fit. 200x100 in 100x100: AH*PW 20000 > AW*PH 10000, the width's ratio is the smaller: 100 wide, 100*100/200 =
    // 50 high, top (100 - 50) / 2 = 25
    { "fit, wider than the area",            UnderlaySize::Fit, upoMiddle,    200, 100, 100, 100, { 0, 25, 100, 75 },   { 0, 0, 200, 100 } },
    // 100x200 in 300x100: 10000 <= 60000: 100 high, 100*100/200 = 50 wide, left (300 - 50) / 2 = 125
    { "fit, taller than the area",           UnderlaySize::Fit, upoMiddle,    100, 200, 300, 100, { 125, 0, 175, 100 }, { 0, 0, 100, 200 } },
    // 10x10 in 30x20: 200 <= 300: 20 high, 20 wide (enlarged), left 5
    { "fit, enlarged",                       UnderlaySize::Fit, upoMiddle,    10, 10, 30, 20,     { 5, 0, 25, 20 },     { 0, 0, 10, 10 } },
    // 3x2 in 10x10: 30 > 20: 10 wide, 2*10/3 = 6.67 rounds to 7 high, top (10 - 7) / 2 = 1
    { "fit, a height that rounds up",        UnderlaySize::Fit, upoMiddle,    3, 2, 10, 10,       { 0, 1, 10, 8 },      { 0, 0, 3, 2 } },
    // 4x3 in 2x10: 40 > 6: 2 wide, 3*2/4 = 1.5, halves up: 2 high, top (10 - 2) / 2 = 4
    { "fit, a half rounds up",               UnderlaySize::Fit, upoMiddle,    4, 3, 2, 10,        { 0, 4, 2, 6 },       { 0, 0, 4, 3 } },
    // 1x1 in 4x3: 3 <= 4: 3 high, 3 wide, left (4 - 3) / 2 = 0: the odd pixel on the right
    { "fit, the odd pixel on the right",     UnderlaySize::Fit, upoMiddle,    1, 1, 4, 3,         { 0, 0, 3, 3 },       { 0, 0, 1, 1 } },
    // 1000x1 in 10x10: 10 wide, 1*10/1000 = 0.01 rounds to 0, made 1; top (10 - 1) / 2 = 4
    { "fit, a side that rounds to 0 is 1",   UnderlaySize::Fit, upoMiddle,    1000, 1, 10, 10,    { 0, 4, 10, 5 },      { 0, 0, 1000, 1 } },
    // 20x10 in 40x20: 400 = 400, the height's branch: 20 high, 20*20/10 = 40 wide
    { "fit, equal proportions",              UnderlaySize::Fit, upoMiddle,    20, 10, 40, 20,     { 0, 0, 40, 20 },     { 0, 0, 20, 10 } },

    // Fill. 200x100 in 100x100: AH*PW 20000 >= AW*PH 10000: the source is 100 high, 100*100/100 = 100 wide, left
    // (200 - 100) / 2 = 50
    { "fill, wider than the area",           UnderlaySize::Fill, upoMiddle,   200, 100, 100, 100, { 0, 0, 100, 100 },   { 50, 0, 150, 100 } },
    // 100x200 in 100x50: 5000 < 20000: the source is 100 wide, 50*100/100 = 50 high, top (200 - 50) / 2 = 75
    { "fill, taller than the area",          UnderlaySize::Fill, upoMiddle,   100, 200, 100, 50,  { 0, 0, 100, 50 },    { 0, 75, 100, 125 } },
    // 10x10 in 3x7: 70 >= 30: 10 high, 3*10/7 = 4.29 rounds to 4 wide, left (10 - 4) / 2 = 3
    { "fill, a width that rounds down",      UnderlaySize::Fill, upoMiddle,   10, 10, 3, 7,       { 0, 0, 3, 7 },       { 3, 0, 7, 10 } },
    // 2x5 in 4x3: 6 < 20: 2 wide, 3*2/4 = 1.5, halves up: 2 high, top (5 - 2) / 2 = 1
    { "fill, a half rounds up",              UnderlaySize::Fill, upoMiddle,   2, 5, 4, 3,         { 0, 0, 4, 3 },       { 0, 1, 2, 3 } },
    // 4x2 in 40x40: 160 >= 80: 2 high, 40*2/40 = 2 wide, left (4 - 2) / 2 = 1 (enlarged 20 times)
    { "fill, enlarged",                      UnderlaySize::Fill, upoMiddle,   4, 2, 40, 40,       { 0, 0, 40, 40 },     { 1, 0, 3, 2 } },
    // 20x10 in 40x20: equal: the whole picture
    { "fill, equal proportions",             UnderlaySize::Fill, upoMiddle,   20, 10, 40, 20,     { 0, 0, 40, 20 },     { 0, 0, 20, 10 } },

    // Actual. 200x100 in 100x150: 100 wide (the area's), 100 high (the picture's); destination top (150 - 100) / 2 =
    // 25; source left (200 - 100) / 2 = 50
    { "actual, wider, lower",                UnderlaySize::Actual, upoMiddle, 200, 100, 100, 150, { 0, 25, 100, 125 },  { 50, 0, 150, 100 } },
    // 5x3 in 10x10: left (10 - 5) / 2 = 2, top (10 - 3) / 2 = 3
    { "actual, smaller",                     UnderlaySize::Actual, upoMiddle, 5, 3, 10, 10,       { 2, 3, 7, 6 },       { 0, 0, 5, 3 } },
    // 9x9 in 4x4: 4 by 4; source left and top (9 - 4) / 2 = 2
    { "actual, larger",                      UnderlaySize::Actual, upoMiddle, 9, 9, 4, 4,         { 0, 0, 4, 4 },       { 2, 2, 6, 6 } },

    // Fit at the right: the size and the source as in the middle, the destination's right at the area's right (left =
    // area width - the width), its top as in the middle. 200x100 in 100x100: 100x50 at top 25: left 100 - 100 = 0
    { "fit right, wider than the area",      UnderlaySize::Fit, upoRight, 200, 100, 100, 100, { 0, 25, 100, 75 }, { 0, 0, 200, 100 } },
    // 100x200 in 300x100: 50x100: left 300 - 50 = 250
    { "fit right, taller than the area",     UnderlaySize::Fit, upoRight, 100, 200, 300, 100, { 250, 0, 300, 100 }, { 0, 0, 100, 200 } },
    // 10x10 in 30x20: 20x20 (enlarged): left 10
    { "fit right, enlarged",                 UnderlaySize::Fit, upoRight, 10, 10, 30, 20,     { 10, 0, 30, 20 },  { 0, 0, 10, 10 } },
    // 1x1 in 4x3: 3x3; in the middle the odd pixel is on the right, at the right it is on the left: left 4 - 3 = 1
    { "fit right, the odd pixel on the left", UnderlaySize::Fit, upoRight, 1, 1, 4, 3,        { 1, 0, 4, 3 },     { 0, 0, 1, 1 } },
    // 4x3 in 2x10: 2x2 at top (10 - 2) / 2 = 4, the whole width
    { "fit right, centered vertically",      UnderlaySize::Fit, upoRight, 4, 3, 2, 10,        { 0, 4, 2, 6 },     { 0, 0, 4, 3 } },
    // 3x2 in 10x9: AH*PW 27 > AW*PH 20, the width's ratio is the smaller: 10 wide, 2*10/3 = 6.67 rounds to 7 high, top
    // (9 - 7) / 2 = 1; left 10 - 10 = 0
    { "fit right, as wide as the area",      UnderlaySize::Fit, upoRight, 3, 2, 10, 9,        { 0, 1, 10, 8 },    { 0, 0, 3, 2 } },
    { "fit right, no area height",           UnderlaySize::Fit, upoRight, 10, 10, 10, 0,      { 0, 0, 0, 0 },     { 0, 0, 0, 0 } },

    // empty
    { "no picture width",                    UnderlaySize::Fit, upoMiddle,    0, 10, 10, 10,      { 0, 0, 0, 0 },       { 0, 0, 0, 0 } },
    { "no area height",                      UnderlaySize::Fill, upoMiddle,   10, 10, 10, 0,      { 0, 0, 0, 0 },       { 0, 0, 0, 0 } },
    { "a negative area width",               UnderlaySize::Actual, upoMiddle, 10, 10, -5, 10,     { 0, 0, 0, 0 },       { 0, 0, 0, 0 } },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    const PlaceCase &c = cases [i] ;
    UnderlayRect d = R (-1, -1, -1, -1) ;
    UnderlayRect s = R (-1, -1, -1, -1) ;
    UnderlayPlace (c.Size, c.Position, c.PictureWidth, c.PictureHeight, c.AreaWidth, c.AreaHeight, &d, &s) ;
    CHECK_CONTEXT ("%s: destination %s, expected %s", c.Name, Show (d).c_str (), Show (c.Destination).c_str ()) ;
    CHECK (Same (d, c.Destination)) ;
    CHECK_CONTEXT ("%s: source %s, expected %s", c.Name, Show (s).c_str (), Show (c.Source).c_str ()) ;
    CHECK (Same (s, c.Source)) ;
  }

  // a position that is none counts as the middle
  static const int none [] = { -1, 9, 1000 } ;
  for (size_t i = 0 ; i < sizeof (none) / sizeof (none [0]) ; i++)
  {
    UnderlayRect d ;
    UnderlayRect s ;
    UnderlayPlace (UnderlaySize::Actual, none [i], 5, 3, 10, 10, &d, &s) ;
    CHECK_CONTEXT ("position %d: as the middle, (2, 3, 7, 6), got %s", none [i], Show (d).c_str ()) ;
    CHECK (Same (d, R (2, 3, 7, 6)) && Same (s, R (0, 0, 5, 3))) ;
  }
}

// One picture in one area at all nine positions. The two directions do not depend on each other, so three offsets
// across (at the left, in the center, at the right) and three down (at the top, in the middle, at the bottom) say all
// nine.
struct NineCase
{
  const char    *Name ;
  UnderlaySize  Size ;
  int           Picture [2] ;         // width and height
  int           Area [2] ;
  int           Shown [2] ;           // the destination's width and height ...
  int           Left [3] ;            // ... its left at the three places across, and its top at the three down
  int           Top [3] ;
  int           Part [2] ;            // the same of the source
  int           PartLeft [3] ;
  int           PartTop [3] ;
} ;

TEST_GROUP (UnderlayNinePositions)
{
  // An area of 101x60. "over" is the room left over (the larger less the smaller): the offsets are 0, over / 2 rounded
  // down, and over.
  static const NineCase cases [] =
  {
    // 60 * 200 = 12000 > 101 * 90 = 9090: 101 wide, 90 * 101 / 200 = 45.45 -> 45 high; over 15 down
    { "fit, wider",         UnderlaySize::Fit,    { 200, 90 }, { 101, 60 }, { 101, 45 }, { 0, 0, 0 },   { 0, 7, 15 },
                                                                            { 200, 90 }, { 0, 0, 0 },   { 0, 0, 0 } },
    // 60 * 51 = 3060 <= 9090: 60 high, 51 * 60 / 90 = 34 wide; over 67 across
    { "fit, taller",        UnderlaySize::Fit,    { 51, 90 },  { 101, 60 }, { 34, 60 },  { 0, 33, 67 }, { 0, 0, 0 },
                                                                            { 51, 90 },  { 0, 0, 0 },   { 0, 0, 0 } },
    // 60 * 10 = 600 <= 101 * 7 = 707: 60 high, 10 * 60 / 7 = 85.71 -> 86 wide (enlarged); over 15 across
    { "fit, smaller",       UnderlaySize::Fit,    { 10, 7 },   { 101, 60 }, { 86, 60 },  { 0, 7, 15 },  { 0, 0, 0 },
                                                                            { 10, 7 },   { 0, 0, 0 },   { 0, 0, 0 } },
    { "fit, the same size", UnderlaySize::Fit,    { 101, 60 }, { 101, 60 }, { 101, 60 }, { 0, 0, 0 },   { 0, 0, 0 },
                                                                            { 101, 60 }, { 0, 0, 0 },   { 0, 0, 0 } },
    // 60 * 201 = 12060 >= 9090: the source 90 high, 101 * 90 / 60 = 151.5 -> 152 wide; over 49 across
    { "fill, wider",        UnderlaySize::Fill,   { 201, 90 }, { 101, 60 }, { 101, 60 }, { 0, 0, 0 },   { 0, 0, 0 },
                                                                            { 152, 90 }, { 0, 24, 49 }, { 0, 0, 0 } },
    // 60 * 50 = 3000 < 101 * 91 = 9191: the source 50 wide, 60 * 50 / 101 = 29.70 -> 30 high; over 61 down
    { "fill, taller",       UnderlaySize::Fill,   { 50, 91 },  { 101, 60 }, { 101, 60 }, { 0, 0, 0 },   { 0, 0, 0 },
                                                                            { 50, 30 },  { 0, 0, 0 },   { 0, 30, 61 } },
    // 600 < 707: the source 10 wide, 60 * 10 / 101 = 5.94 -> 6 high; over 1 down
    { "fill, smaller",      UnderlaySize::Fill,   { 10, 7 },   { 101, 60 }, { 101, 60 }, { 0, 0, 0 },   { 0, 0, 0 },
                                                                            { 10, 6 },   { 0, 0, 0 },   { 0, 0, 1 } },
    { "fill, the same size", UnderlaySize::Fill,  { 101, 60 }, { 101, 60 }, { 101, 60 }, { 0, 0, 0 },   { 0, 0, 0 },
                                                                            { 101, 60 }, { 0, 0, 0 },   { 0, 0, 0 } },
    // larger both ways: the part of it the area holds; over 99 across and 31 down
    { "actual, larger",     UnderlaySize::Actual, { 200, 91 }, { 101, 60 }, { 101, 60 }, { 0, 0, 0 },   { 0, 0, 0 },
                                                                            { 101, 60 }, { 0, 49, 99 }, { 0, 15, 31 } },
    // smaller both ways: all of it; over 91 across and 53 down
    { "actual, smaller",    UnderlaySize::Actual, { 10, 7 },   { 101, 60 }, { 10, 7 },   { 0, 45, 91 }, { 0, 26, 53 },
                                                                            { 10, 7 },   { 0, 0, 0 },   { 0, 0, 0 } },
    // wider and lower: over 99 across in the picture, 25 down in the area
    { "actual, wider and lower", UnderlaySize::Actual, { 200, 35 }, { 101, 60 }, { 101, 35 }, { 0, 0, 0 }, { 0, 12, 25 },
                                                                            { 101, 35 }, { 0, 49, 99 }, { 0, 0, 0 } },
    // narrower and higher: over 51 across in the area, 31 down in the picture
    { "actual, narrower and higher", UnderlaySize::Actual, { 50, 91 }, { 101, 60 }, { 50, 60 }, { 0, 25, 51 }, { 0, 0, 0 },
                                                                            { 50, 60 },  { 0, 0, 0 },   { 0, 15, 31 } },
    { "actual, the same size", UnderlaySize::Actual, { 101, 60 }, { 101, 60 }, { 101, 60 }, { 0, 0, 0 }, { 0, 0, 0 },
                                                                            { 101, 60 }, { 0, 0, 0 },   { 0, 0, 0 } },
  } ;
  static const int positions [3] [3] = { { upoTopLeft,    upoTop,    upoTopRight },
                                         { upoLeft,       upoMiddle, upoRight },
                                         { upoBottomLeft, upoBottom, upoBottomRight } } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
    for (int row = 0 ; row < 3 ; row++)
      for (int column = 0 ; column < 3 ; column++)
      {
        const NineCase &c = cases [i] ;
        UnderlayRect d ;
        UnderlayRect s ;
        UnderlayRect dest = R (c.Left [column], c.Top [row], c.Left [column] + c.Shown [0], c.Top [row] + c.Shown [1]) ;
        UnderlayRect part = R (c.PartLeft [column], c.PartTop [row], c.PartLeft [column] + c.Part [0], c.PartTop [row] + c.Part [1]) ;
        UnderlayPlace (c.Size, positions [row] [column], c.Picture [0], c.Picture [1], c.Area [0], c.Area [1], &d, &s) ;
        CHECK_CONTEXT ("%s, position %d: destination %s, expected %s; source %s, expected %s", c.Name, positions [row] [column],
                       Show (d).c_str (), Show (dest).c_str (), Show (s).c_str (), Show (part).c_str ()) ;
        CHECK (Same (d, dest) && Same (s, part)) ;
      }
}

// the side lengths of the pictures and of the areas for the two groups below: every combination of four of them
const int           Sides [] = { 1, 2, 3, 5, 8, 13, 20, 21, 64, 101 } ;
const int           SideCount = sizeof (Sides) / sizeof (Sides [0]) ;

// all of those placements as one number: FNV-1a of the eight numbers of the two rectangles, four bytes each, the low
// byte first
unsigned long long PlacementsHash (UnderlaySize size, int position)
{
  unsigned long long h = 14695981039346656037ULL ;

  for (int i = 0 ; i < SideCount * SideCount * SideCount * SideCount ; i++)
  {
    UnderlayRect d ;
    UnderlayRect s ;
    UnderlayPlace (size, position, Sides [i / (SideCount * SideCount * SideCount)], Sides [i / (SideCount * SideCount) % SideCount],
                   Sides [i / SideCount % SideCount], Sides [i % SideCount], &d, &s) ;
    const int v [8] = { d.Left, d.Top, d.Right, d.Bottom, s.Left, s.Top, s.Right, s.Bottom } ;
    for (int j = 0 ; j < 8 ; j++)
      for (int k = 0 ; k < 4 ; k++)
        h = (h ^ ((unsigned) v [j] >> (8 * k) & 0xFF)) * 1099511628211ULL ;
  }
  return (h) ;
}

TEST_GROUP (UnderlayPlacementsFixed)
{
  // The sums and the roundings of these four must stay as they are, to the pixel: a picture that somebody has behind
  // his text does not move with another version of the program.
  CHECK_CONTEXT ("fit in the middle, 10000 placements") ;
  CHECK_EQ (PlacementsHash (UnderlaySize::Fit, upoMiddle), 12770952339116916821ULL) ;
  CHECK_CONTEXT ("fill in the middle, 10000 placements") ;
  CHECK_EQ (PlacementsHash (UnderlaySize::Fill, upoMiddle), 15031180595932079829ULL) ;
  CHECK_CONTEXT ("actual in the middle, 10000 placements") ;
  CHECK_EQ (PlacementsHash (UnderlaySize::Actual, upoMiddle), 727541886119922085ULL) ;
  CHECK_CONTEXT ("fit at the right, 10000 placements") ;
  CHECK_EQ (PlacementsHash (UnderlaySize::Fit, upoRight), 10211829356317429675ULL) ;
}

// whether a span standing in a whole is at its start (where 0), in its center (1) or at its end (2); in the center what
// is left over is the same on both sides, or one more after the span
bool StandsAt (int where, int from, int to, int whole)
{
  int after = whole - to ;

  return (where == 0 ? from == 0 : where == 2 ? after == 0 : after == from || after == from + 1) ;
}

// whether a x b has the proportions of w x h, with one of its two sides rounded, and at least 1
bool SameShape (long long w, long long h, long long a, long long b)
{
  return (2 * llabs (a * h - w * b) <= h || 2 * llabs (b * w - h * a) <= w || (a == 1 && 2 * w * b <= h) ||
          (b == 1 && 2 * h * a <= w)) ;
}

// what is wrong with a placement, by the rules in pvunderlay.h; NULL when nothing is
const char *Wrong (UnderlaySize size, int position, int pw, int ph, int aw, int ah)
{
  UnderlayRect d ;
  UnderlayRect s ;
  UnderlayRect dm ;
  UnderlayRect sm ;

  UnderlayPlace (size, position, pw, ph, aw, ah, &d, &s) ;
  UnderlayPlace (size, upoMiddle, pw, ph, aw, ah, &dm, &sm) ;
  int dw = d.Right - d.Left ;
  int dh = d.Bottom - d.Top ;
  int sw = s.Right - s.Left ;
  int sh = s.Bottom - s.Top ;
  if (UnderlayEmpty (d) || UnderlayEmpty (s))
    return ("nothing shown") ;
  if (d.Left < 0 || d.Top < 0 || d.Right > aw || d.Bottom > ah)
    return ("not inside the area") ;
  if (s.Left < 0 || s.Top < 0 || s.Right > pw || s.Bottom > ph)
    return ("not inside the picture") ;
  if (dw != dm.Right - dm.Left || dh != dm.Bottom - dm.Top || sw != sm.Right - sm.Left || sh != sm.Bottom - sm.Top)
    return ("another size than in the middle") ;
  switch (size)
  {
    case UnderlaySize::Fit :
         if (sw != pw || sh != ph)
           return ("fit: not all of the picture") ;
         if ((dw != aw && dh != ah) || !SameShape (pw, ph, dw, dh))
           return ("fit: not the picture's proportions, or smaller than the area allows") ;
         break ;

    case UnderlaySize::Fill :
         if (dw != aw || dh != ah)
           return ("fill: the area is not covered") ;
         if ((sw != pw && sh != ph) || !SameShape (aw, ah, sw, sh))
           return ("fill: not the area's proportions, or more cut off than need be") ;
         break ;

    case UnderlaySize::Actual :
         if (dw != sw || dh != sh)
           return ("actual: not one pixel for one") ;
         if (dw != (pw < aw ? pw : aw) || dh != (ph < ah ? ph : ah))
           return ("actual: less than there is room for") ;
         break ;
  }
  if (!StandsAt (position % 3, d.Left, d.Right, aw) || !StandsAt (position % 3, s.Left, s.Right, pw))
    return ("not at its place across") ;
  if (!StandsAt (position / 3, d.Top, d.Bottom, ah) || !StandsAt (position / 3, s.Top, s.Bottom, ph))
    return ("not at its place down") ;
  return (NULL) ;
}

TEST_GROUP (UnderlayPlacementsRules)
{
  for (int size = 0 ; size < 3 ; size++)
    for (int position = 0 ; position < UnderlayPositionCount ; position++)
    {
      int wrong = 0 ;
      char first [160] = "" ;
      for (int i = 0 ; i < SideCount * SideCount * SideCount * SideCount ; i++)
      {
        int pw = Sides [i / (SideCount * SideCount * SideCount)] ;
        int ph = Sides [i / (SideCount * SideCount) % SideCount] ;
        int aw = Sides [i / SideCount % SideCount] ;
        int ah = Sides [i % SideCount] ;
        const char *what = Wrong ((UnderlaySize) size, position, pw, ph, aw, ah) ;
        if (what != NULL && wrong++ == 0)
          snprintf (first, sizeof (first), "%dx%d in %dx%d: %s", pw, ph, aw, ah, what) ;
      }
      CHECK_CONTEXT ("size %d, position %d: %d of 10000 placements wrong, the first %s", size, position, wrong, first) ;
      CHECK_EQ (wrong, 0) ;
    }
}

TEST_GROUP (UnderlayBesideText)
{
  // beside the text: at the right (positions 2, 5 and 8), with the sizes that leave room beside the picture
  for (int position = 0 ; position < UnderlayPositionCount ; position++)
  {
    bool right = position == upoTopRight || position == upoRight || position == upoBottomRight ;
    CHECK_CONTEXT ("fit, position %d", position) ;
    CHECK_EQ (UnderlayBesideText (UnderlaySize::Fit, position), right) ;
    CHECK_CONTEXT ("actual, position %d", position) ;
    CHECK_EQ (UnderlayBesideText (UnderlaySize::Actual, position), right) ;
    CHECK_CONTEXT ("fill, position %d: behind all of the text", position) ;
    CHECK_EQ (UnderlayBesideText (UnderlaySize::Fill, position), false) ;
  }
}

//------------------------------------------------------------------------------------------------------------------------
// The scaler

TEST_GROUP (UnderlayRowBytes)
{
  static const int bytes [] [2] = { { 1, 4 }, { 2, 8 }, { 3, 12 }, { 4, 12 }, { 5, 16 }, { 0, 0 } } ;
  for (size_t i = 0 ; i < sizeof (bytes) / sizeof (bytes [0]) ; i++)
  {
    CHECK_CONTEXT ("width %d: 3 bytes a pixel, padded to a multiple of 4", bytes [i] [0]) ;
    CHECK_EQ (UnderlayRowBytes (bytes [i] [0]), (size_t) bytes [i] [1]) ;
  }
}

// whether an output of this size is refused, as asking for the memory would be
bool NoSuchOutput (int width, int height)
{
  try
  {
    UnderlayImageBytes (width, height) ;
  }
  catch (std::bad_alloc&)
  {
    return (true) ;
  }
  return (false) ;
}

TEST_GROUP (UnderlayImageBytes)
{
  const bool narrow = sizeof (size_t) == 4 ;
  CHECK_EQ (UnderlayImageBytes (100, 60), (size_t) 24000) ;
  CHECK_EQ (UnderlayImageBytes (0, 60), (size_t) 0) ;
  CHECK_EQ (UnderlayImageBytes (16384, 16384), (size_t) 1 << 30) ;
  // a 32-bit program cannot have one block of 2 GB, and the product for 4 GB would be 0 there
  CHECK_CONTEXT ("2 GB, a program of %d bits", (int) sizeof (size_t) * 8) ;
  CHECK_EQ (NoSuchOutput (32768, 16384), narrow) ;
  CHECK_CONTEXT ("4 GB, a program of %d bits", (int) sizeof (size_t) * 8) ;
  CHECK_EQ (NoSuchOutput (65536, 16384), narrow) ;
  CHECK_CONTEXT ("more than any program can have") ;
  CHECK (NoSuchOutput (INT_MAX, INT_MAX)) ;
}

// one row of output pixels against the red, green and blue values expected (alpha given separately)
void CheckRow (const unsigned char *out, const unsigned char *rgb, int n, int alpha, const char *name, int row)
{
  for (int x = 0 ; x < n ; x++)
    for (int c = 0 ; c < 4 ; c++)
    {
      CHECK_CONTEXT ("%s: row %d, pixel %d, channel %d", name, row, x, c) ;
      CHECK_EQ ((int) out [x * 4 + c], c == 3 ? alpha : (int) rgb [x * 3 + c]) ;
    }
}

// the same red, green and blue in every pixel of a row from a list of red values: green 255 - red, blue red / 2
std::vector<unsigned char> Channels (const int *red, int n)
{
  std::vector<unsigned char> v ((size_t) n * 3) ;
  for (int i = 0 ; i < n ; i++)
  {
    v [i * 3] = (unsigned char) red [i] ;
    v [i * 3 + 1] = (unsigned char) (255 - red [i]) ;
    v [i * 3 + 2] = (unsigned char) (red [i] / 2) ;
  }
  return (v) ;
}

TEST_GROUP (UnderlayScaleCopy)
{
  // 1:1 copies exactly, with the channels and the rows in their places: 3x2, every pixel different
  static const unsigned char rgb [] =
  {
    1, 2, 3,      4, 5, 6,      7, 8, 9,
    10, 11, 12,   13, 14, 15,   16, 17, 18,
  } ;
  Picture p (3, 2, rgb) ;
  unsigned char out [3 * 2 * 4] ;
  memset (out, 0xEE, sizeof (out)) ;
  UnderlayScale (&p.Bits [0], 3, 2, R (0, 0, 3, 2), out, 3, 2, 12, 77) ;
  CheckRow (out, rgb, 3, 77, "1:1", 0) ;
  CheckRow (out + 12, rgb + 9, 3, 77, "1:1", 1) ;

  // a part of a picture, 1:1: the 4x3 picture's (1, 1) to (3, 2) is row 1, pixels 1 and 2
  static const unsigned char big [] =
  {
    0, 0, 0,   1, 1, 1,     2, 2, 2,     3, 3, 3,
    4, 4, 4,   50, 60, 70,  80, 90, 100, 7, 7, 7,
    8, 8, 8,   9, 9, 9,     10, 10, 10,  11, 11, 11,
  } ;
  Picture q (4, 3, big) ;
  unsigned char part [2 * 4] ;
  UnderlayScale (&q.Bits [0], 4, 3, R (1, 1, 3, 2), part, 2, 1, 8, 255) ;
  static const unsigned char partWant [] = { 50, 60, 70, 80, 90, 100 } ;
  CheckRow (part, partWant, 2, 255, "a part, 1:1", 0) ;

  // the stride: the bytes between the rows are not written
  unsigned char strided [2 * 20] ;
  memset (strided, 0xEE, sizeof (strided)) ;
  UnderlayScale (&p.Bits [0], 3, 2, R (0, 0, 3, 2), strided, 3, 2, 20, 0) ;
  CheckRow (strided, rgb, 3, 0, "stride 20", 0) ;
  CheckRow (strided + 20, rgb + 9, 3, 0, "stride 20", 1) ;
  bool untouched = true ;
  for (int i = 12 ; i < 20 ; i++)
    untouched = untouched && strided [i] == 0xEE && strided [20 + i] == 0xEE ;
  CHECK_CONTEXT ("stride 20: the 8 bytes after each row untouched") ;
  CHECK (untouched) ;
}

struct LineCase
{
  const char    *Name ;
  int           Source ;              // pixels in the row
  int           Red [6] ;             // their red values (green 255 - red, blue red / 2)
  int           Output ;              // pixels out
  int           Want [6] [3] ;        // red, green, blue expected
} ;

TEST_GROUP (UnderlayScaleLine)
{
  static const LineCase cases [] =
  {
    // reducing 4 to 2: output 0 covers source 0 and 1 wholly, output 1 covers 2 and 3.
    // red (10 + 20) / 2 = 15, (30 + 41) / 2 = 35.5 -> 36; green (245 + 235) / 2 = 240, (225 + 214) / 2 = 219.5 -> 220;
    // blue (5 + 10) / 2 = 7.5 -> 8, (15 + 20) / 2 = 17.5 -> 18
    { "reducing 4 to 2", 4, { 10, 20, 30, 41 }, 2, { { 15, 240, 8 }, { 36, 220, 18 } } },
    // reducing 3 to 2: output 0 covers 0 to 1.5: source 0 weight 1, source 1 weight 0.5; output 1 covers 1.5 to 3.
    // red (0 + 45) / 1.5 = 30, (45 + 180) / 1.5 = 150; green (255 + 82.5) / 1.5 = 225, (82.5 + 75) / 1.5 = 105;
    // blue (0 + 22.5) / 1.5 = 15, (22.5 + 90) / 1.5 = 75
    { "reducing 3 to 2", 3, { 0, 90, 180 }, 2, { { 30, 225, 15 }, { 150, 105, 75 } } },
    // reducing 3 to 2 with remainders: red (10 + 10) / 1.5 = 13.33 -> 13, (10 + 31) / 1.5 = 27.33 -> 27;
    // green (245 + 117.5) / 1.5 = 241.67 -> 242, (117.5 + 224) / 1.5 = 227.67 -> 228;
    // blue (5 + 5) / 1.5 = 6.67 -> 7, (5 + 15) / 1.5 = 13.33 -> 13
    { "reducing 3 to 2, rounded", 3, { 10, 20, 31 }, 2, { { 13, 242, 7 }, { 27, 228, 13 } } },
    // enlarging 2 to 4: t = (k + 0.5) * 2 / 4 - 0.5 = -0.25, 0.25, 0.75, 1.25: source 0; 0.75 s0 + 0.25 s1;
    // 0.25 s0 + 0.75 s1; source 1 (clamped). red 0, 50, 150, 200; green 255, 205, 105, 55; blue 0, 25, 75, 100
    { "enlarging 2 to 4", 2, { 0, 200 }, 4, { { 0, 255, 0 }, { 50, 205, 25 }, { 150, 105, 75 }, { 200, 55, 100 } } },
    // enlarging 2 to 3: t = -1/6, 0.5, 7/6: source 0; half of each; source 1. red 0, 127.5 -> 128, 255;
    // green 255, 127.5 -> 128, 0; blue 0, 63.5 -> 64, 127
    { "enlarging 2 to 3", 2, { 0, 255 }, 3, { { 0, 255, 0 }, { 128, 128, 64 }, { 255, 0, 127 } } },
    // enlarging 1 to 3: every t clamps to source 0
    { "enlarging 1 to 3", 1, { 99 }, 3, { { 99, 156, 49 }, { 99, 156, 49 }, { 99, 156, 49 } } },
    // reducing 6 to 4 a row of one value: every average is that value
    { "reducing 6 to 4, one value", 6, { 77, 77, 77, 77, 77, 77 }, 4, { { 77, 178, 38 }, { 77, 178, 38 }, { 77, 178, 38 }, { 77, 178, 38 } } },
    // reducing 5 to 1: the average of all: red (1 + 2 + 3 + 4 + 5) / 5 = 3; green (254 + ... + 250) / 5 = 252;
    // blue (0 + 1 + 1 + 2 + 2) / 5 = 1.2 -> 1
    { "reducing 5 to 1", 5, { 1, 2, 3, 4, 5 }, 1, { { 3, 252, 1 } } },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    const LineCase &c = cases [i] ;
    std::vector<unsigned char> rgb = Channels (c.Red, c.Source) ;
    unsigned char want [6 * 3] ;
    for (int x = 0 ; x < c.Output ; x++)
      for (int k = 0 ; k < 3 ; k++)
        want [x * 3 + k] = (unsigned char) c.Want [x] [k] ;
    // across: one row
    Picture across (c.Source, 1, &rgb [0]) ;
    unsigned char out [6 * 4] ;
    UnderlayScale (&across.Bits [0], c.Source, 1, R (0, 0, c.Source, 1), out, c.Output, 1, sizeof (out), 128) ;
    std::string name = std::string (c.Name) + ", across" ;
    CheckRow (out, want, c.Output, 128, name.c_str (), 0) ;
    // down: the same values in one column, so that the other direction follows the same rule
    Picture down (1, c.Source, &rgb [0]) ;
    unsigned char column [6 * 4] ;
    UnderlayScale (&down.Bits [0], 1, c.Source, R (0, 0, 1, c.Source), column, 1, c.Output, 4, 128) ;
    name = std::string (c.Name) + ", down" ;
    for (int y = 0 ; y < c.Output ; y++)
      CheckRow (column + y * 4, want + y * 3, 1, 128, name.c_str (), y) ;
  }
}

TEST_GROUP (UnderlayScaleBoth)
{
  // 2x2 to 1x1, reducing both ways: the average of the four, rounded once.
  // red (0 + 100 + 200 + 255) / 4 = 138.75 -> 139; green 255; blue (1 + 2 + 3 + 4) / 4 = 2.5 -> 3
  static const unsigned char square [] = { 0, 255, 1,   100, 255, 2,
                                           200, 255, 3, 255, 255, 4 } ;
  Picture p (2, 2, square) ;
  unsigned char out [4] ;
  UnderlayScale (&p.Bits [0], 2, 2, R (0, 0, 2, 2), out, 1, 1, 4, 200) ;
  static const unsigned char want [] = { 139, 255, 3 } ;
  CheckRow (out, want, 1, 200, "2x2 to 1x1", 0) ;

  // rounded once, not once per direction: 2x2 with red 0, 1 / 0, 0 to 1x1 is 1 / 4 = 0.25 -> 0; rounding each row
  // first (0.5 -> 1, then 0) and then the column (0.5 -> 1) would give 1
  static const unsigned char once [] = { 0, 0, 0,   1, 0, 0,
                                         0, 0, 0,   0, 0, 0 } ;
  Picture q (2, 2, once) ;
  UnderlayScale (&q.Bits [0], 2, 2, R (0, 0, 2, 2), out, 1, 1, 4, 0) ;
  CHECK_CONTEXT ("rounded once: 1 / 4 = 0.25 rounds to 0") ;
  CHECK_EQ ((int) out [0], 0) ;

  // reducing across and enlarging down: 2x1 with red 0 and 100 to 1x2: across (0 + 100) / 2 = 50; down, one source
  // row: both rows 50. green (255 + 155) / 2 = 205, blue (0 + 50) / 2 = 25
  static const unsigned char mixed [] = { 0, 255, 0,   100, 155, 50 } ;
  Picture m (2, 1, mixed) ;
  unsigned char two [2 * 4] ;
  UnderlayScale (&m.Bits [0], 2, 1, R (0, 0, 2, 1), two, 1, 2, 4, 9) ;
  static const unsigned char mixedWant [] = { 50, 205, 25 } ;
  CheckRow (two, mixedWant, 1, 9, "reducing across, enlarging down", 0) ;
  CheckRow (two + 4, mixedWant, 1, 9, "reducing across, enlarging down", 1) ;

  // enlarging both ways, 2x2 to 4x4: weights 3/4 and 1/4 inside (as "enlarging 2 to 4"), so pixel (1, 1) is
  // 9/16 p00 + 3/16 p01 + 3/16 p10 + 1/16 p11. With red 0, 160 / 32, 255: (0 + 480 + 96 + 255) / 16 = 51.94 -> 52.
  // Pixel (2, 1): 3/16 p00 + 9/16 p01 + 1/16 p10 + 3/16 p11 = (0 + 1440 + 32 + 765) / 16 = 139.81 -> 140.
  // The corners are the corner pixels (clamped).
  static const unsigned char corners [] = { 0, 0, 0,    160, 0, 0,
                                            32, 0, 0,   255, 0, 0 } ;
  Picture e (2, 2, corners) ;
  unsigned char grid [4 * 4 * 4] ;
  UnderlayScale (&e.Bits [0], 2, 2, R (0, 0, 2, 2), grid, 4, 4, 16, 255) ;
  static const int expect [] [3] = { { 1, 1, 52 }, { 2, 1, 140 }, { 0, 0, 0 }, { 3, 0, 160 }, { 0, 3, 32 }, { 3, 3, 255 } } ;
  for (size_t i = 0 ; i < sizeof (expect) / sizeof (expect [0]) ; i++)
  {
    CHECK_CONTEXT ("enlarging 2x2 to 4x4: red of pixel (%d, %d)", expect [i] [0], expect [i] [1]) ;
    CHECK_EQ ((int) grid [(expect [i] [1] * 4 + expect [i] [0]) * 4], expect [i] [2]) ;
  }
}

//------------------------------------------------------------------------------------------------------------------------
// A part of the scaled picture

// a picture whose pixels differ enough from their neighbors for a misplaced one to show
std::vector<unsigned char> Varied (int w, int h)
{
  std::vector<unsigned char> v ((size_t) w * h * 3) ;
  for (int y = 0 ; y < h ; y++)
    for (int x = 0 ; x < w ; x++)
    {
      unsigned char *p = &v [((size_t) y * w + x) * 3] ;
      p [0] = (unsigned char) ((x * 37 + y * 91 + 5) % 256) ;
      p [1] = (unsigned char) ((x * 17 + y * 53 + 101) % 256) ;
      p [2] = (unsigned char) ((x * x * 7 + y * 29 + 3) % 256) ;
    }
  return (v) ;
}

// whether part (the pixels of window, stride bytes a row) is the part there of whole (width pixels a row), byte for
// byte
bool IsCrop (const std::vector<unsigned char> &whole, int width, const UnderlayRect &window, const unsigned char *part,
             size_t stride)
{
  for (int y = window.Top ; y < window.Bottom ; y++)
    if (memcmp (part + (size_t) (y - window.Top) * stride, &whole [((size_t) y * width + window.Left) * 4],
                (size_t) (window.Right - window.Left) * 4) != 0)
      return (false) ;
  return (true) ;
}

struct PartCase
{
  const char    *Name ;
  UnderlayRect  Source ;              // of the 13x7 picture
  int           Width ;               // the output
  int           Height ;
} ;

TEST_GROUP (UnderlayScalePart)
{
  std::vector<unsigned char> rgb = Varied (13, 7) ;
  Picture p (13, 7, &rgb [0]) ;
  static const PartCase cases [] =
  {
    { "1:1",                              { 0, 0, 13, 7 },  13, 7 },
    { "reducing both ways",               { 0, 0, 13, 7 },  5, 3 },
    { "enlarging both ways",              { 0, 0, 13, 7 },  40, 23 },
    { "reducing across, enlarging down",  { 0, 0, 13, 7 },  6, 19 },
    { "a part of the picture, enlarged",  { 2, 1, 11, 6 },  31, 17 },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    const PartCase &c = cases [i] ;
    int W = c.Width ;
    int H = c.Height ;
    std::vector<unsigned char> whole ((size_t) W * H * 4) ;
    UnderlayScale (&p.Bits [0], 13, 7, c.Source, &whole [0], W, H, (size_t) W * 4, 90) ;
    // windows onto it: all of it, each corner pixel, the middle, a row across, a column down, the lower right part
    const UnderlayRect windows [] =
    {
      R (0, 0, W, H), R (0, 0, 1, 1), R (W - 1, 0, W, 1), R (0, H - 1, 1, H), R (W - 1, H - 1, W, H),
      R (W / 3, H / 3, W - W / 3, H - H / 3), R (0, H / 2, W, H / 2 + 1), R (W / 2, 0, W / 2 + 1, H),
      R (W / 2, H / 2, W, H),
    } ;
    for (size_t j = 0 ; j < sizeof (windows) / sizeof (windows [0]) ; j++)
    {
      const UnderlayRect &w = windows [j] ;
      int ww = w.Right - w.Left ;
      int wh = w.Bottom - w.Top ;
      // (a stride 8 bytes wider than a row, the buffer filled with a value that is not the alpha, shows what is written)
      size_t stride = (size_t) ww * 4 + 8 ;
      std::vector<unsigned char> part (stride * wh, 0xEE) ;
      UnderlayScalePart (&p.Bits [0], 13, 7, c.Source, W, H, w, &part [0], stride, 90) ;
      CHECK_CONTEXT ("%s, to %dx%d: the window %s is the whole output's part there", c.Name, W, H, Show (w).c_str ()) ;
      CHECK (IsCrop (whole, W, w, &part [0], stride)) ;
      bool untouched = true ;
      for (int y = 0 ; y < wh ; y++)
        for (size_t b = (size_t) ww * 4 ; b < stride ; b++)
          untouched = untouched && part [y * stride + b] == 0xEE ;
      CHECK_CONTEXT ("%s, to %dx%d: the window %s: nothing written beyond each row", c.Name, W, H, Show (w).c_str ()) ;
      CHECK (untouched) ;
    }
  }

  // values, not only agreement: enlarging 2x2 to 4x4 as in the group above gives red 52 at (1, 1) and 140 at (2, 1)
  static const unsigned char corners [] = { 0, 0, 0,    160, 0, 0,
                                            32, 0, 0,   255, 0, 0 } ;
  Picture e (2, 2, corners) ;
  unsigned char two [2 * 4] ;
  memset (two, 0xEE, sizeof (two)) ;
  UnderlayScalePart (&e.Bits [0], 2, 2, R (0, 0, 2, 2), 4, 4, R (1, 1, 3, 2), two, 8, 255) ;
  CHECK_CONTEXT ("enlarging 2x2 to 4x4, the window (1, 1) to (3, 2): red 52 and 140, alpha 255 (got %d and %d, alpha %d and %d)",
                 two [0], two [4], two [3], two [7]) ;
  CHECK (two [0] == 52 && two [4] == 140 && two [3] == 255 && two [7] == 255) ;

  // a window that is empty, or reaches outside the output, writes nothing
  static const UnderlayRect bad [] = { { 1, 1, 1, 3 }, { 2, 2, 4, 2 }, { -1, 0, 2, 2 }, { 0, 0, 5, 2 }, { 0, 3, 2, 5 } } ;
  for (size_t i = 0 ; i < sizeof (bad) / sizeof (bad [0]) ; i++)
  {
    unsigned char out [16 * 4] ;
    memset (out, 0xEE, sizeof (out)) ;
    UnderlayScalePart (&e.Bits [0], 2, 2, R (0, 0, 2, 2), 4, 4, bad [i], out, 16, 255) ;
    bool untouched = true ;
    for (size_t b = 0 ; b < sizeof (out) ; b++)
      untouched = untouched && out [b] == 0xEE ;
    CHECK_CONTEXT ("the window %s of a 4x4 output: nothing written", Show (bad [i]).c_str ()) ;
    CHECK (untouched) ;
  }
}

//------------------------------------------------------------------------------------------------------------------------
// The prepared image and the rows copied

TEST_GROUP (UnderlayPrepare)
{
  // a 160x50 picture of one color in a 100x50 client area whose text area starts at 20: the area is 80x50; fit:
  // 50 * 160 = 8000 > 80 * 50 = 4000, the width's ratio is the smaller: 80 wide, 50 * 80 / 160 = 25 high, top
  // (50 - 25) / 2 = 12: the picture at (20, 12) to (100, 37), every pixel the color with the alpha
  std::vector<unsigned char> flat (160 * 50 * 3) ;
  for (size_t i = 0 ; i < flat.size () ; i += 3)
  {
    flat [i] = 200 ;
    flat [i + 1] = 100 ;
    flat [i + 2] = 50 ;
  }
  Picture p (160, 50, &flat [0]) ;
  UnderlayImage image ;
  CHECK_CONTEXT ("fit in the text area: prepared") ;
  CHECK (UnderlayPrepare (&image, 100, 50, R (20, 0, 100, 50), R (20, 0, 100, 50), &p.Bits [0], 160, 50, UnderlaySize::Fit, upoMiddle, 102)) ;
  CHECK_CONTEXT ("fit in the text area: the picture at %s", Show (image.Picture).c_str ()) ;
  CHECK (Same (image.Picture, R (20, 12, 100, 37))) ;
  CHECK_CONTEXT ("fit in the text area: the size and the area recorded") ;
  CHECK (image.ClientWidth == 100 && image.ClientHeight == 50 && Same (image.Area, R (20, 0, 100, 50))) ;
  CHECK_CONTEXT ("fit in the text area: 80 x 25 pixels") ;
  if (CHECK_EQ (image.Pixels.size (), (size_t) 80 * 25 * 4))
  {
    bool all = true ;
    for (size_t i = 0 ; i < image.Pixels.size () ; i += 4)
      all = all && image.Pixels [i] == 200 && image.Pixels [i + 1] == 100 && image.Pixels [i + 2] == 50 && image.Pixels [i + 3] == 102 ;
    CHECK_CONTEXT ("fit in the text area: every pixel 200, 100, 50 with alpha 102") ;
    CHECK (all) ;
  }

  // an area larger than the client area is clipped to it first: 100x50 in 100x50, the whole client area
  CHECK_CONTEXT ("an area clipped to the client area") ;
  CHECK (UnderlayPrepare (&image, 100, 50, R (-5, -3, 120, 60), R (0, 0, 100, 50), &p.Bits [0], 160, 50, UnderlaySize::Fill, upoMiddle, 255)) ;
  CHECK_CONTEXT ("an area clipped to the client area: the picture at %s", Show (image.Picture).c_str ()) ;
  CHECK (Same (image.Picture, R (0, 0, 100, 50))) ;
  CHECK_CONTEXT ("an area clipped to the client area: the area recorded as given") ;
  CHECK (Same (image.Area, R (-5, -3, 120, 60))) ;

  // nothing to show
  CHECK_CONTEXT ("no bitmap") ;
  CHECK (!UnderlayPrepare (&image, 100, 50, R (20, 0, 100, 50), R (20, 0, 100, 50), NULL, 160, 50, UnderlaySize::Fit, upoMiddle, 255)) ;
  CHECK_CONTEXT ("no bitmap: no picture, no pixels, the size recorded") ;
  CHECK (UnderlayEmpty (image.Picture) && image.Pixels.empty () && image.ClientWidth == 100 && image.ClientHeight == 50) ;
  CHECK_CONTEXT ("a text area outside the client area") ;
  CHECK (!UnderlayPrepare (&image, 100, 50, R (100, 0, 140, 50), R (100, 0, 140, 50), &p.Bits [0], 160, 50, UnderlaySize::Fit, upoMiddle, 255)) ;
  CHECK_CONTEXT ("a picture of no height") ;
  CHECK (!UnderlayPrepare (&image, 100, 50, R (20, 0, 100, 50), R (20, 0, 100, 50), &p.Bits [0], 160, 0, UnderlaySize::Fit, upoMiddle, 255)) ;
  CHECK_CONTEXT ("a picture of no height: no picture") ;
  CHECK (UnderlayEmpty (image.Picture) && image.Pixels.empty ()) ;
}

//------------------------------------------------------------------------------------------------------------------------
// The picture's place: the picture is placed once, and a window shows the part of it that it covers

// the whole picture as it is placed in a place w x h, to compare a window's part with: where it is in the place, and
// its pixels
struct Reference
{
  UnderlayRect                Destination ;
  int                         Width ;
  int                         Height ;
  std::vector<unsigned char>  Pixels ;

  Reference (const Picture &p, UnderlaySize size, int position, int w, int h, unsigned char alpha)
  {
    UnderlayRect s ;
    UnderlayPlace (size, position, p.Width, p.Height, w, h, &Destination, &s) ;
    Width = Destination.Right - Destination.Left ;
    Height = Destination.Bottom - Destination.Top ;
    Pixels.resize ((size_t) Width * Height * 4) ;
    UnderlayScale (&p.Bits [0], p.Width, p.Height, s, &Pixels [0], Width, Height, (size_t) Width * 4, alpha) ;
  }
} ;

// whether the pixels an image holds are the reference's at the same places; placeLeft and placeTop: where the place
// is in the image's client coordinates
bool IsPartOf (const UnderlayImage &image, const Reference &ref, int placeLeft, int placeTop)
{
  const UnderlayRect &p = image.Picture ;
  if (UnderlayEmpty (p) || image.Pixels.size () != (size_t) (p.Right - p.Left) * (p.Bottom - p.Top) * 4)
    return (false) ;
  int left = placeLeft + ref.Destination.Left ;
  int top = placeTop + ref.Destination.Top ;
  UnderlayRect window = R (p.Left - left, p.Top - top, p.Right - left, p.Bottom - top) ;
  if (window.Left < 0 || window.Top < 0 || window.Right > ref.Width || window.Bottom > ref.Height)
    return (false) ;
  return (IsCrop (ref.Pixels, ref.Width, window, &image.Pixels [0], (size_t) (p.Right - p.Left) * 4)) ;
}

TEST_GROUP (UnderlayPreparePlace)
{
  std::vector<unsigned char> rgb = Varied (16, 10) ;
  Picture p (16, 10, &rgb [0]) ;

  // A file's window 100 wide whose text area starts at 20, with room for 100 rows of pixels when no message pane is
  // under it: the place is (20, 0) to (100, 100). Fit there: 100 * 16 = 1600 > 80 * 10 = 800, the width's ratio is
  // the smaller: 80 wide, 10 * 80 / 16 = 50 high, top (100 - 50) / 2 = 25: the picture at (20, 25) to (100, 75).
  UnderlayRect place = R (20, 0, 100, 100) ;
  Reference ref (p, UnderlaySize::Fit, upoMiddle, 80, 100, 77) ;
  CHECK_CONTEXT ("the picture in a place 80x100: at %s of the place", Show (ref.Destination).c_str ()) ;
  CHECK (Same (ref.Destination, R (0, 25, 80, 75))) ;

  // with no message pane the window is 100 high and shows all of it
  UnderlayImage open ;
  CHECK_CONTEXT ("the whole place in view: prepared") ;
  CHECK (UnderlayPrepare (&open, 100, 100, R (20, 0, 100, 100), place, &p.Bits [0], 16, 10, UnderlaySize::Fit, upoMiddle, 77)) ;
  CHECK_CONTEXT ("the whole place in view: placed at %s, held %s", Show (open.Placed).c_str (), Show (open.Picture).c_str ()) ;
  CHECK (Same (open.Placed, R (20, 25, 100, 75)) && Same (open.Picture, R (20, 25, 100, 75))) ;
  CHECK_CONTEXT ("the whole place in view: the place recorded (%s)", Show (open.Place).c_str ()) ;
  CHECK (Same (open.Place, place)) ;
  CHECK_CONTEXT ("the whole place in view: the pixels of the whole picture") ;
  CHECK (IsPartOf (open, ref, 20, 0)) ;

  // The message pane comes: the window is 40 high now, and its place is what it was. The picture stays where it is
  // and as large as it is; the window holds its rows 25 to 39 only, the picture's first 15 rows.
  UnderlayImage shut ;
  CHECK_CONTEXT ("a pane has come under the window: prepared") ;
  CHECK (UnderlayPrepare (&shut, 100, 40, R (20, 0, 100, 40), place, &p.Bits [0], 16, 10, UnderlaySize::Fit, upoMiddle, 77)) ;
  CHECK_CONTEXT ("a pane has come under the window: the picture placed at %s, where it was", Show (shut.Placed).c_str ()) ;
  CHECK (Same (shut.Placed, R (20, 25, 100, 75))) ;
  CHECK_CONTEXT ("a pane has come under the window: held %s", Show (shut.Picture).c_str ()) ;
  CHECK (Same (shut.Picture, R (20, 25, 100, 40))) ;
  CHECK_CONTEXT ("a pane has come under the window: 80 x 15 pixels, the first 15 rows of the picture as it was") ;
  CHECK (shut.Pixels.size () == (size_t) 80 * 15 * 4 && open.Pixels.size () >= shut.Pixels.size () &&
         memcmp (&shut.Pixels [0], &open.Pixels [0], shut.Pixels.size ()) == 0) ;

  // The message pane itself, below a splitter 4 high and starting 5 pixels left of the window: its client area is
  // 110 x 56 and its text area starts at 4. Seen from the pane the same place is (25, -44) to (105, 56) and the picture
  // (25, -19) to (105, 31). The pane holds the part in its own text area, (25, 0) to (105, 31): the picture's rows 19 to
  // 49. (Its rows 15 to 18 are behind the splitter.)
  UnderlayRect seen = R (25, -44, 105, 56) ;
  UnderlayImage pane ;
  CHECK_CONTEXT ("the pane under the window: prepared") ;
  CHECK (UnderlayPrepare (&pane, 110, 56, R (4, 0, 110, 56), seen, &p.Bits [0], 16, 10, UnderlaySize::Fit, upoMiddle, 77)) ;
  CHECK_CONTEXT ("the pane under the window: placed at %s, held %s", Show (pane.Placed).c_str (), Show (pane.Picture).c_str ()) ;
  CHECK (Same (pane.Placed, R (25, -19, 105, 31)) && Same (pane.Picture, R (25, 0, 105, 31))) ;
  CHECK_CONTEXT ("the pane under the window: the picture's rows 19 to 49, as the whole picture has them") ;
  CHECK (IsPartOf (pane, ref, 25, -44)) ;
  // the two parts are one picture: the pane's first row is the row 19 below the top of the picture shown above it
  CHECK_CONTEXT ("the pane under the window: its first row is row 19 of the picture in the window above") ;
  CHECK (pane.Pixels.size () >= (size_t) 80 * 4 && open.Pixels.size () >= (size_t) 80 * 20 * 4 &&
         memcmp (&pane.Pixels [0], &open.Pixels [(size_t) 19 * 80 * 4], (size_t) 80 * 4) == 0) ;

  // a text area narrower than the picture holds the columns it covers: from 40 to 90 of the pane, the picture's
  // columns 15 to 64
  UnderlayImage narrow ;
  CHECK_CONTEXT ("a narrower text area: prepared") ;
  CHECK (UnderlayPrepare (&narrow, 110, 56, R (40, 0, 90, 56), seen, &p.Bits [0], 16, 10, UnderlaySize::Fit, upoMiddle, 77)) ;
  CHECK_CONTEXT ("a narrower text area: held %s", Show (narrow.Picture).c_str ()) ;
  CHECK (Same (narrow.Picture, R (40, 0, 90, 31))) ;
  CHECK_CONTEXT ("a narrower text area: the picture's columns 15 to 64 of its rows 19 to 49") ;
  CHECK (IsPartOf (narrow, ref, 25, -44)) ;

  // Fit at the right in a place that reaches beyond the client area: a scroll bar 17 wide has come, the client area is 83
  // wide and no longer 100, and the place still ends at 100. A 20x10 picture fitted in 90x20: 20 * 20 = 400 <= 90 * 10
  // = 900, the height's ratio is the smaller: 20 high, 20 * 20 / 10 = 40 wide; against the right edge its left is
  // 90 - 40 = 50. The picture at (60, 0) to (100, 20); the window holds (60, 0) to (83, 20), its first 23 columns.
  std::vector<unsigned char> rgb2 = Varied (20, 10) ;
  Picture q (20, 10, &rgb2 [0]) ;
  Reference right (q, UnderlaySize::Fit, upoRight, 90, 20, 30) ;
  CHECK_CONTEXT ("Fit at the right in a place 90x20: at %s of the place", Show (right.Destination).c_str ()) ;
  CHECK (Same (right.Destination, R (50, 0, 90, 20))) ;
  UnderlayImage bar ;
  CHECK_CONTEXT ("a scroll bar over the place's right edge: prepared") ;
  CHECK (UnderlayPrepare (&bar, 83, 20, R (10, 0, 83, 20), R (10, 0, 100, 20), &q.Bits [0], 20, 10,
                          UnderlaySize::Fit, upoRight, 30)) ;
  CHECK_CONTEXT ("a scroll bar over the place's right edge: placed at %s, held %s", Show (bar.Placed).c_str (),
                 Show (bar.Picture).c_str ()) ;
  CHECK (Same (bar.Placed, R (60, 0, 100, 20)) && Same (bar.Picture, R (60, 0, 83, 20))) ;
  CHECK_CONTEXT ("a scroll bar over the place's right edge: the picture's first 23 columns") ;
  CHECK (IsPartOf (bar, right, 10, 0)) ;

  // Fill covers the place, not the window: a place (-5, -3) to (120, 60) around a client area 100x50 is 125x63; the
  // window holds what is inside its client area, the filled place's part from (5, 3)
  Reference fill (p, UnderlaySize::Fill, upoMiddle, 125, 63, 255) ;
  UnderlayImage around ;
  CHECK_CONTEXT ("Fill in a place around the window: prepared") ;
  CHECK (UnderlayPrepare (&around, 100, 50, R (0, 0, 100, 50), R (-5, -3, 120, 60), &p.Bits [0], 16, 10,
                          UnderlaySize::Fill, upoMiddle, 255)) ;
  CHECK_CONTEXT ("Fill in a place around the window: placed at %s, held %s", Show (around.Placed).c_str (),
                 Show (around.Picture).c_str ()) ;
  CHECK (Same (around.Placed, R (-5, -3, 120, 60)) && Same (around.Picture, R (0, 0, 100, 50))) ;
  CHECK_CONTEXT ("Fill in a place around the window: the filled place's part from (5, 3)") ;
  CHECK (IsPartOf (around, fill, -5, -3)) ;

  // nothing of the picture in this window: the place lies wholly above the pane, (25, -144) to (105, -44); the picture
  // is placed there all the same, at (25, -119) to (105, -69)
  UnderlayImage none ;
  CHECK_CONTEXT ("the picture ends above the window: nothing to show") ;
  CHECK (!UnderlayPrepare (&none, 110, 56, R (4, 0, 110, 56), R (25, -144, 105, -44), &p.Bits [0], 16, 10,
                           UnderlaySize::Fit, upoMiddle, 77)) ;
  CHECK_CONTEXT ("the picture ends above the window: no picture, no pixels; the place recorded, placed at %s",
                 Show (none.Placed).c_str ()) ;
  CHECK (UnderlayEmpty (none.Picture) && none.Pixels.empty () && Same (none.Place, R (25, -144, 105, -44)) &&
         Same (none.Placed, R (25, -119, 105, -69))) ;
  CHECK_CONTEXT ("an empty place: nothing to show") ;
  CHECK (!UnderlayPrepare (&none, 100, 50, R (20, 0, 100, 50), R (20, 10, 100, 10), &p.Bits [0], 16, 10,
                           UnderlaySize::Fit, upoMiddle, 77)) ;
  CHECK_CONTEXT ("an empty place: nothing placed, no picture, no pixels; the place recorded") ;
  CHECK (UnderlayEmpty (none.Picture) && UnderlayEmpty (none.Placed) && none.Pixels.empty () &&
         Same (none.Place, R (20, 10, 100, 10))) ;
}

// The pixels of a place 80x100 as windows onto it show them, four bytes a pixel, all 0 where there is no picture. The
// windows meet at column cutX and row cutY of the place, each with client coordinates of its own; with a cut at the
// place's end one window covers all of that direction. across: with the strength across the picture, the text ending at
// column 30 of the place.
std::vector<unsigned char> Assembled (const Picture &p, UnderlaySize size, int position, bool across, int cutX, int cutY)
{
  const int                   xs [3] = { 0, cutX, 80 } ;
  const int                   ys [3] = { 0, cutY, 100 } ;
  std::vector<unsigned char>  all (80 * 100 * 4, 0) ;

  for (int i = 0 ; i < 4 ; i++)
  {
    int left = xs [i % 2] ;
    int top = ys [i / 2] ;
    int w = xs [i % 2 + 1] - left ;
    int h = ys [i / 2 + 1] - top ;
    UnderlayImage image ;
    if (w <= 0 || h <= 0 || !UnderlayPrepare (&image, w, h, R (0, 0, w, h), R (-left, -top, 80 - left, 100 - top), &p.Bits [0],
                                              p.Width, p.Height, size, position, 90))
      continue ;
    if (across)
      UnderlayFadeColumns (&image, 20, 30 - left, true) ;
    const UnderlayRect &r = image.Picture ;
    size_t bytes = (size_t) (r.Right - r.Left) * 4 ;
    for (int y = r.Top ; y < r.Bottom ; y++)
      memcpy (&all [((size_t) (top + y) * 80 + left + r.Left) * 4], &image.Pixels [(size_t) (y - r.Top) * bytes], bytes) ;
  }
  return (all) ;
}

TEST_GROUP (UnderlayWindowsJoin)
{
  // a picture that reaches across both cuts at every size and position (Fit: 97 * 100 / 123 = 78.9, so 79 x 100), and one
  // smaller than each of the four windows, which at some positions lies in one of them and at others across a cut
  std::vector<unsigned char> big = Varied (97, 123) ;
  std::vector<unsigned char> little = Varied (16, 11) ;
  const Picture pictures [2] = { Picture (97, 123, &big [0]), Picture (16, 11, &little [0]) } ;

  for (int k = 0 ; k < 2 ; k++)
    for (int size = 0 ; size < 3 ; size++)
      for (int position = 0 ; position < UnderlayPositionCount ; position++)
      {
        const Picture &p = pictures [k] ;
        std::vector<unsigned char> one = Assembled (p, (UnderlaySize) size, position, false, 80, 100) ;
        // (the one window shows the picture as it is placed: its pixels where they belong, nothing elsewhere)
        Reference ref (p, (UnderlaySize) size, position, 80, 100, 90) ;
        std::vector<unsigned char> want (one.size (), 0) ;
        for (int y = 0 ; y < ref.Height ; y++)
          memcpy (&want [((size_t) (ref.Destination.Top + y) * 80 + ref.Destination.Left) * 4], &ref.Pixels [(size_t) y * ref.Width * 4],
                  (size_t) ref.Width * 4) ;
        CHECK_CONTEXT ("%dx%d, size %d, position %d: one window, the picture at %s", p.Width, p.Height, size, position,
                       Show (ref.Destination).c_str ()) ;
        CHECK (one == want) ;
        CHECK_CONTEXT ("%dx%d, size %d, position %d: four windows show what one does", p.Width, p.Height, size, position) ;
        CHECK (Assembled (p, (UnderlaySize) size, position, false, 37, 60) == one) ;
        CHECK_CONTEXT ("%dx%d, size %d, position %d: and with the strength across the picture", p.Width, p.Height, size, position) ;
        CHECK (Assembled (p, (UnderlaySize) size, position, true, 37, 60) == Assembled (p, (UnderlaySize) size, position, true, 80, 100)) ;
      }
}

// the red value of a picture pixel that shows where it came from
int Code (int x, int y)
{
  return (10 * x + y + 1) ;
}

TEST_GROUP (UnderlayCopyRows)
{
  // a 4x3 picture, red = 10 x + y + 1, 1:1 (actual) in a client area 10x8 whose text area starts at 2: the area is
  // 8x8, the picture at (2 + (8 - 4) / 2, (8 - 3) / 2) = (4, 2) to (8, 5)
  unsigned char rgb [4 * 3 * 3] ;
  for (int y = 0 ; y < 3 ; y++)
    for (int x = 0 ; x < 4 ; x++)
    {
      rgb [(y * 4 + x) * 3] = (unsigned char) Code (x, y) ;
      rgb [(y * 4 + x) * 3 + 1] = 7 ;
      rgb [(y * 4 + x) * 3 + 2] = 9 ;
    }
  Picture p (4, 3, rgb) ;
  UnderlayImage image ;
  if (!CHECK (UnderlayPrepare (&image, 10, 8, R (2, 0, 10, 8), R (2, 0, 10, 8), &p.Bits [0], 4, 3, UnderlaySize::Actual, upoMiddle, 64)))
    return ;
  CHECK_CONTEXT ("the picture at %s", Show (image.Picture).c_str ()) ;
  CHECK (Same (image.Picture, R (4, 2, 8, 5))) ;

  struct CopyCase
  {
    const char    *Name ;
    UnderlayRect  Window ;
    bool          Touches ;
  } ;
  static const CopyCase cases [] =
  {
    { "a line above the picture",               { 2, 0, 10, 2 },  false },
    { "the two lines through its top",          { 2, 2, 10, 4 },  true },
    { "a part of it",                           { 5, 3, 7, 8 },   true },
    { "the area below it",                      { 2, 5, 10, 8 },  false },
    { "right of it (its right is outside it)",  { 8, 0, 10, 8 },  false },
    { "the whole client area",                  { 0, 0, 10, 8 },  true },
    { "an empty rectangle",                     { 4, 3, 4, 4 },   false },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    const CopyCase &c = cases [i] ;
    int w = c.Window.Right - c.Window.Left ;
    int h = c.Window.Bottom - c.Window.Top ;
    std::vector<unsigned char> out ((size_t) (w > 0 ? w : 0) * (h > 0 ? h : 0) * 4 + 4, 0) ;
    out.back () = 0xEE ;                            // a guard byte after the rectangle's pixels
    CHECK_CONTEXT ("%s: the result", c.Name) ;
    CHECK_EQ (UnderlayCopyRows (image, c.Window, &out [0]), c.Touches) ;
    bool right = true ;
    for (int y = c.Window.Top ; y < c.Window.Bottom ; y++)
      for (int x = c.Window.Left ; x < c.Window.Right ; x++)
      {
        const unsigned char *q = &out [((size_t) (y - c.Window.Top) * w + (x - c.Window.Left)) * 4] ;
        bool inside = x >= 4 && x < 8 && y >= 2 && y < 5 ;
        if (inside)
          right = right && q [0] == Code (x - 4, y - 2) && q [1] == 7 && q [2] == 9 && q [3] == 64 ;
        else
          right = right && q [0] == 0 && q [1] == 0 && q [2] == 0 && q [3] == 0 ;
      }
    CHECK_CONTEXT ("%s: the picture's pixels in their places, zero elsewhere", c.Name) ;
    CHECK (right) ;
    CHECK_CONTEXT ("%s: nothing written after the rectangle's pixels", c.Name) ;
    CHECK_EQ ((int) out.back (), 0xEE) ;
  }

  // no picture prepared: nothing is copied
  UnderlayImage none ;
  unsigned char one [4] = { 0, 0, 0, 0 } ;
  CHECK_CONTEXT ("an image with no picture") ;
  CHECK (!UnderlayCopyRows (none, R (0, 0, 1, 1), one)) ;
}

//------------------------------------------------------------------------------------------------------------------------
// The current line and the selections: the rows held back, their factor, and the rows copied with it

std::string ShowRows (const UnderlayRows &rows)
{
  std::string s ;
  char        buffer [40] ;

  for (int i = 0 ; i < rows.Count ; i++)
  {
    snprintf (buffer, sizeof (buffer), "%s[%d,%d)", i > 0 ? " " : "", rows.Ranges [i].Top, rows.Ranges [i].Bottom) ;
    s += buffer ;
  }
  return (s) ;
}

TEST_GROUP (UnderlayRowsAdd)
{
  UnderlayRows r ;
  CHECK_CONTEXT ("a new set is empty") ;
  CHECK_EQ (r.Count, 0) ;

  struct Step
  {
    const char  *Name ;
    int         Top ;
    int         Bottom ;
    const char  *Want ;
  } ;
  static const Step steps [] =
  {
    { "one range",                                    10, 20, "[10,20)" },
    { "a second below it, apart",                     30, 40, "[10,20) [30,40)" },
    { "one that touches the first (20 is its bottom)", 20, 25, "[10,25) [30,40)" },
    { "one above them, apart: in its place by its top", 5, 8, "[5,8) [10,25) [30,40)" },
    { "one inside a range: nothing changes",          12, 13, "[5,8) [10,25) [30,40)" },
    { "an empty range: nothing",                      50, 50, "[5,8) [10,25) [30,40)" },
    { "a reversed range: nothing",                    60, 55, "[5,8) [10,25) [30,40)" },
    { "one over all three: one range",                7, 31,  "[5,40)" },
    { "one that covers it and more",                  -10, 60, "[-10,60)" },
  } ;
  for (size_t i = 0 ; i < sizeof (steps) / sizeof (steps [0]) ; i++)
  {
    UnderlayRowsAdd (&r, steps [i].Top, steps [i].Bottom) ;
    std::string got = ShowRows (r) ;
    CHECK_CONTEXT ("%s: [%d,%d) added, got %s", steps [i].Name, steps [i].Top, steps [i].Bottom, got.c_str ()) ;
    CHECK_EQ (got, std::string (steps [i].Want)) ;
  }

  // Beyond the capacity (16): sixteen ranges [100 i, 100 i + 10), gaps of 90; a seventeenth at [1520, 1530) leaves a
  // gap of 10 after [1500, 1510): the smallest, so those two become [1500, 1530)
  UnderlayRows full ;
  for (int i = 0 ; i < 16 ; i++)
    UnderlayRowsAdd (&full, 100 * i, 100 * i + 10) ;
  CHECK_CONTEXT ("sixteen ranges kept") ;
  CHECK_EQ (full.Count, 16) ;
  UnderlayRows nearest = full ;
  UnderlayRowsAdd (&nearest, 1520, 1530) ;
  CHECK_CONTEXT ("a seventeenth: the nearest two merged, got %s", ShowRows (nearest).c_str ()) ;
  CHECK (nearest.Count == 16 && nearest.Ranges [15].Top == 1500 && nearest.Ranges [15].Bottom == 1530 &&
         nearest.Ranges [14].Top == 1400 && nearest.Ranges [0].Top == 0 && nearest.Ranges [0].Bottom == 10) ;
  // all gaps equal (90): the uppermost pair, [0, 10) and [100, 110), becomes [0, 110)
  UnderlayRows equal = full ;
  UnderlayRowsAdd (&equal, 1600, 1610) ;
  CHECK_CONTEXT ("a seventeenth with equal gaps: the uppermost pair merged, got %s", ShowRows (equal).c_str ()) ;
  CHECK (equal.Count == 16 && equal.Ranges [0].Top == 0 && equal.Ranges [0].Bottom == 110 &&
         equal.Ranges [1].Top == 200 && equal.Ranges [15].Top == 1600 && equal.Ranges [15].Bottom == 1610) ;
  // a merge only ever holds back more: every row held before still is
  bool kept = true ;
  for (int i = 0 ; i < 16 ; i++)
    for (int y = 100 * i ; y < 100 * i + 10 ; y++)
    {
      bool in = false ;
      for (int j = 0 ; j < equal.Count ; j++)
        in = in || (y >= equal.Ranges [j].Top && y < equal.Ranges [j].Bottom) ;
      kept = kept && in ;
    }
  CHECK_CONTEXT ("after the merge every row held before is held") ;
  CHECK (kept) ;

  CHECK_CONTEXT ("the same ranges compare the same, others not") ;
  CHECK (UnderlaySameRows (full, full)) ;
  CHECK (!UnderlaySameRows (full, equal)) ;
  CHECK (!UnderlaySameRows (full, UnderlayRows ())) ;
  CHECK (UnderlaySameRows (UnderlayRows (), UnderlayRows ())) ;
  CHECK_CONTEXT ("a NULL set: nothing happens") ;
  UnderlayRowsAdd (NULL, 0, 10) ;
  CHECK (true) ;
}

// the factor of a row as N / M; 1 (as 1 / 1) when UnderlayRowFactor says it is 1
std::pair<unsigned long long, unsigned long long> Factor (const UnderlayRows *rows, int fade, int line, int y)
{
  unsigned long long n = 0 ;
  unsigned long long m = 0 ;
  if (!UnderlayRowFactor (rows, fade, line, y, &n, &m))
    return (std::make_pair (1ULL, 1ULL)) ;
  return (std::make_pair (n, m)) ;
}

struct FactorCase
{
  const char          *Name ;
  int                 Fade ;
  int                 Line ;
  int                 Y ;
  unsigned long long  N ;                           // N / M expected; 1 / 1: the factor is 1
  unsigned long long  M ;
  int                 Alpha ;                       // an alpha of 102 times the factor, rounded
} ;

// Worked by hand from pvunderlay.h. One range [10, 20) unless the name says otherwise. Fade 9: n = 10, n^3 = 1000,
// M = 100000, N = 100000 - Line (1000 - d^2 (30 - 2 d)).
TEST_GROUP (UnderlayRowFactor)
{
  UnderlayRows one ;
  UnderlayRowsAdd (&one, 10, 20) ;
  static const FactorCase cases [] =
  {
    // inside: d = 0, N = 100000 - 75 * 1000 = 25000: 102 / 4 = 25.5, halves up: 26
    { "inside the range (its top row)",        9, 75, 10, 25000, 100000, 26 },
    { "inside the range (its last row)",       9, 75, 19, 25000, 100000, 26 },
    // the first row below it: d = 1: 1000 - 1 * 28 = 972, N = 100000 - 72900 = 27100: 27.64 -> 28
    { "d = 1 below",                           9, 75, 20, 27100, 100000, 28 },
    // the row above its top: d = 10 - 9 = 1, the same
    { "d = 1 above",                           9, 75, 9,  27100, 100000, 28 },
    // the middle: d = 5: 1000 - 25 * 20 = 500, N = 100000 - 37500 = 62500: 63.75 -> 64
    { "d = 5 below (the middle)",              9, 75, 24, 62500, 100000, 64 },
    { "d = 5 above",                           9, 75, 5,  62500, 100000, 64 },
    // d = 9 = Fade: 1000 - 81 * 12 = 28, N = 100000 - 2100 = 97900: 99.86 -> 100
    { "d = 9, the end of the fade",            9, 75, 28, 97900, 100000, 100 },
    { "d = 9 above",                           9, 75, 1,  97900, 100000, 100 },
    // d = 10: beyond the fade
    { "d = 10 below: beyond",                  9, 75, 29, 1, 1, 102 },
    { "d = 10 above: beyond",                  9, 75, 0,  1, 1, 102 },
    { "far away",                              9, 75, 500, 1, 1, 102 },
    // fade 0: n = 1, M = 100; inside N = 100 - 75 = 25; the next row beyond
    { "fade 0: inside",                        0, 75, 15, 25, 100, 26 },
    { "fade 0: the next row is beyond",        0, 75, 20, 1, 1, 102 },
    { "fade 0: the row above",                 0, 75, 9,  1, 1, 102 },
    // a negative fade counts as 0
    { "fade -3: as 0",                         -3, 75, 20, 1, 1, 102 },
    // UnderlayLine 0: nothing held back anywhere
    { "line 0: inside",                        9, 0, 15, 1, 1, 102 },
    { "line 0: d = 1",                         9, 0, 20, 1, 1, 102 },
    // UnderlayLine 100: inside N = 0; d = 1: N = 100000 - 97200 = 2800: 2.86 -> 3
    { "line 100: inside, nothing of the picture", 9, 100, 15, 0, 100000, 0 },
    { "line 100: d = 1",                       9, 100, 20, 2800, 100000, 3 },
    // above 100 counts as 100
    { "line 150: as 100",                      9, 150, 20, 2800, 100000, 3 },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    const FactorCase &c = cases [i] ;
    std::pair<unsigned long long, unsigned long long> f = Factor (&one, c.Fade, c.Line, c.Y) ;
    CHECK_CONTEXT ("%s: fade %d, line %d, row %d: got %llu / %llu", c.Name, c.Fade, c.Line, c.Y, f.first, f.second) ;
    CHECK (f.first == c.N && f.second == c.M) ;
    int alpha = (int) ((2 * 102 * f.first + f.second) / (2 * f.second)) ;
    CHECK_CONTEXT ("%s: alpha 102 becomes %d", c.Name, c.Alpha) ;
    CHECK_EQ (alpha, c.Alpha) ;
  }

  // two ranges whose fades overlap, [10, 20) and [30, 40), fade 9, line 75: the nearer range counts (the larger
  // hold-back). Row 25: 6 from the first, 5 from the second: d = 5. Row 24: 5 and 6: d = 5. Row 20: d = 1 (10 from
  // the second); row 29: d = 1
  UnderlayRows two ;
  UnderlayRowsAdd (&two, 10, 20) ;
  UnderlayRowsAdd (&two, 30, 40) ;
  static const int twoRows [] [2] = { { 25, 62500 }, { 24, 62500 }, { 20, 27100 }, { 29, 27100 }, { 35, 25000 } } ;
  for (size_t i = 0 ; i < sizeof (twoRows) / sizeof (twoRows [0]) ; i++)
  {
    std::pair<unsigned long long, unsigned long long> f = Factor (&two, 9, 75, twoRows [i] [0]) ;
    CHECK_CONTEXT ("two ranges: row %d, the nearer range's factor %d / 100000", twoRows [i] [0], twoRows [i] [1]) ;
    CHECK (f.first == (unsigned long long) twoRows [i] [1] && f.second == 100000) ;
  }
  // symmetric: d rows above a range and d rows below it have the same factor
  bool symmetric = true ;
  for (int d = 1 ; d <= 12 ; d++)
    symmetric = symmetric && Factor (&one, 9, 75, 10 - d) == Factor (&one, 9, 75, 19 + d) ;
  CHECK_CONTEXT ("the fade the same above and below") ;
  CHECK (symmetric) ;
  // the hold-back falls (the factor rises) with every step away
  bool rising = true ;
  for (int y = 21 ; y <= 29 ; y++)
  {
    std::pair<unsigned long long, unsigned long long> a = Factor (&one, 9, 75, y - 1) ;
    std::pair<unsigned long long, unsigned long long> b = Factor (&one, 9, 75, y) ;
    rising = rising && (double) a.first / a.second < (double) b.first / b.second ;
  }
  CHECK_CONTEXT ("the factor rises from the range's edge to the end of the fade") ;
  CHECK (rising) ;

  // a range partly above the window, [-30, 3): rows 0 to 2 inside, row 3 at d = 1, row 12 at d = 10 (beyond)
  UnderlayRows above ;
  UnderlayRowsAdd (&above, -30, 3) ;
  CHECK_CONTEXT ("a range partly above the window: row 0 inside") ;
  CHECK (Factor (&above, 9, 75, 0) == std::make_pair (25000ULL, 100000ULL)) ;
  CHECK_CONTEXT ("a range partly above the window: row 3 at d = 1") ;
  CHECK (Factor (&above, 9, 75, 3) == std::make_pair (27100ULL, 100000ULL)) ;
  CHECK_CONTEXT ("a range partly above the window: row 12 beyond the fade") ;
  CHECK (Factor (&above, 9, 75, 12) == std::make_pair (1ULL, 1ULL)) ;
  // a range wholly above it, [-40, -5) (its last row -6): row 0 at d = 0 - (-5) + 1 = 6 (1000 - 36 * 18 = 352,
  // N = 100000 - 26400 = 73600), row 3 at d = 9, row 4 beyond
  UnderlayRows wholly ;
  UnderlayRowsAdd (&wholly, -40, -5) ;
  CHECK_CONTEXT ("a range wholly above the window fades into it: row 0 at d = 6, row 3 at d = 9, row 4 beyond") ;
  CHECK (Factor (&wholly, 9, 75, 0) == std::make_pair (73600ULL, 100000ULL) &&
         Factor (&wholly, 9, 75, 3) == std::make_pair (97900ULL, 100000ULL) &&
         Factor (&wholly, 9, 75, 4) == std::make_pair (1ULL, 1ULL)) ;

  CHECK_CONTEXT ("no ranges, or NULL: the factor is 1") ;
  CHECK (!UnderlayRowFactor (NULL, 9, 75, 0, NULL, NULL)) ;
  UnderlayRows none ;
  CHECK (!UnderlayRowFactor (&none, 9, 75, 0, NULL, NULL)) ;

  // a long fade at a large row height does not overflow: fade 10 rows of 100 pixels, n = 1001; inside, line 75:
  // N / M = 25 / 100 exactly
  std::pair<unsigned long long, unsigned long long> big = Factor (&one, 1000, 75, 15) ;
  CHECK_CONTEXT ("a fade of 1000 pixel rows: inside 25 / 100 (got %llu / %llu)", big.first, big.second) ;
  CHECK (big.second != 0 && big.first * 100 == big.second * 25) ;
}

TEST_GROUP (UnderlayCopyRowsHeld)
{
  // An image of one column of three pixels a row, 40 rows, at (0, 0) to (3, 40): red the row, green twice the row,
  // blue 7; the alphas differ from pixel to pixel (as beside the text): 102, 200, 255
  UnderlayImage image ;
  image.ClientWidth = 3 ;
  image.ClientHeight = 40 ;
  image.Area = R (0, 0, 3, 40) ;
  image.Picture = R (0, 0, 3, 40) ;
  image.Pixels.resize (3 * 40 * 4) ;
  static const int alphas [3] = { 102, 200, 255 } ;
  for (int y = 0 ; y < 40 ; y++)
    for (int x = 0 ; x < 3 ; x++)
    {
      unsigned char *q = &image.Pixels [((size_t) y * 3 + x) * 4] ;
      q [0] = (unsigned char) y ;
      q [1] = (unsigned char) (2 * y) ;
      q [2] = 7 ;
      q [3] = (unsigned char) alphas [x] ;
    }
  std::vector<unsigned char> plain (image.Pixels.size (), 0) ;
  CHECK_CONTEXT ("copied without rows") ;
  CHECK (UnderlayCopyRows (image, R (0, 0, 3, 40), &plain [0])) ;
  CHECK_CONTEXT ("without rows: byte for byte the image (as before rows existed)") ;
  CHECK (plain == image.Pixels) ;

  // no ranges, or UnderlayLine 0: byte for byte the same as without rows
  UnderlayRows none ;
  UnderlayRows one ;
  UnderlayRowsAdd (&one, 10, 20) ;
  std::vector<unsigned char> out (image.Pixels.size (), 0) ;
  UnderlayCopyRows (image, R (0, 0, 3, 40), &out [0], &none, 18, 75) ;
  CHECK_CONTEXT ("an empty set of rows: byte for byte as without rows") ;
  CHECK (out == plain) ;
  std::fill (out.begin (), out.end (), 0) ;
  UnderlayCopyRows (image, R (0, 0, 3, 40), &out [0], &one, 9, 0) ;
  CHECK_CONTEXT ("UnderlayLine 0: byte for byte as without rows") ;
  CHECK (out == plain) ;

  // the range [10, 20), fade 9, line 75 (the factors of UnderlayRowFactor's cases): each alpha times the factor
  // rounded; 102, 200, 255 inside (1 / 4): 25.5 -> 26, 50, 63.75 -> 64; d = 1 (0.271): 27.64 -> 28, 54.2 -> 54,
  // 69.105 -> 69; d = 5 (0.625): 63.75 -> 64, 125, 159.375 -> 159; d = 9 (0.979): 99.858 -> 100, 195.8 -> 196,
  // 249.645 -> 250; beyond: as they are
  std::fill (out.begin (), out.end (), 0) ;
  CHECK_CONTEXT ("copied with the rows") ;
  CHECK (UnderlayCopyRows (image, R (0, 0, 3, 40), &out [0], &one, 9, 75)) ;
  static const int want [] [4] =
  {
    { 15, 26, 50, 64 }, { 10, 26, 50, 64 }, { 19, 26, 50, 64 }, { 20, 28, 54, 69 }, { 9, 28, 54, 69 },
    { 24, 64, 125, 159 }, { 5, 64, 125, 159 }, { 28, 100, 196, 250 }, { 1, 100, 196, 250 },
    { 0, 102, 200, 255 }, { 29, 102, 200, 255 }, { 39, 102, 200, 255 },
  } ;
  for (size_t i = 0 ; i < sizeof (want) / sizeof (want [0]) ; i++)
  {
    int y = want [i] [0] ;
    const unsigned char *q = &out [(size_t) y * 3 * 4] ;
    CHECK_CONTEXT ("row %d: the alphas %d, %d, %d (got %d, %d, %d)", y, want [i] [1], want [i] [2], want [i] [3], q [3], q [7], q [11]) ;
    CHECK (q [3] == want [i] [1] && q [7] == want [i] [2] && q [11] == want [i] [3]) ;
  }
  bool colors = true ;
  for (size_t k = 0 ; k < out.size () ; k += 4)
    colors = colors && out [k] == image.Pixels [k] && out [k + 1] == image.Pixels [k + 1] && out [k + 2] == image.Pixels [k + 2] ;
  CHECK_CONTEXT ("red, green and blue copied as they are in every row") ;
  CHECK (colors) ;
  bool untouched = true ;
  for (int y = 0 ; y < 40 ; y++)
    if (y == 0 || y >= 29)
      untouched = untouched && memcmp (&out [(size_t) y * 12], &plain [(size_t) y * 12], 12) == 0 ;
  CHECK_CONTEXT ("the rows the fade does not reach: byte for byte as without rows") ;
  CHECK (untouched) ;

  // a window that starts lower: its rows are the window's, not the window's own from 0. Window rows 8 to 11: row 8 at
  // d = 2 (1000 - 4 * 26 = 896, N = 100000 - 67200 = 32800: 102 -> 33.456 -> 33), row 11 inside (26)
  std::vector<unsigned char> part (3 * 4 * 4, 0) ;
  CHECK (UnderlayCopyRows (image, R (0, 8, 3, 12), &part [0], &one, 9, 75)) ;
  CHECK_CONTEXT ("a window from row 8: row 8 at d = 2, alpha 33; row 11 inside, 26 (got %d, %d)", part [3], part [3 * 12 + 3]) ;
  CHECK (part [3] == 33 && part [3 * 12 + 3] == 26) ;
}

//------------------------------------------------------------------------------------------------------------------------
// The measuring of those rows, on a Scintilla window that is never shown (cmedit\display.cpp, UnderlayMeasureRows)

bool HaveScintilla (void)
{
  WNDCLASSEXW wc ;
  memset (&wc, 0, sizeof (wc)) ;
  wc.cbSize = sizeof (wc) ;
  if (GetClassInfoExW (GetModuleHandleW (NULL), L"Scintilla", &wc))
    return (true) ;
  Scintilla_RegisterClasses (GetModuleHandleW (NULL)) ;
  return (GetClassInfoExW (GetModuleHandleW (NULL), L"Scintilla", &wc) != FALSE) ;
}

class SciWindow
{
public:
  HWND        Window ;

  SciWindow (int lines, int width = 300, int height = 200) : Window (NULL)
  {
    if (!HaveScintilla ())
      return ;
    Window = CreateWindowExW (0, L"Scintilla", L"", WS_POPUP, 0, 0, width, height, NULL, NULL, GetModuleHandleW (NULL), NULL) ;
    if (Window == NULL)
      return ;
    Send (SCI_SETVSCROLLBAR, 0) ;
    Send (SCI_SETHSCROLLBAR, 0) ;
    std::string text ;
    char        line [32] ;
    for (int i = 0 ; i < lines ; i++)
    {
      snprintf (line, sizeof (line), "line %d of the text\r\n", i) ;
      text += line ;
    }
    Send (SCI_SETTEXT, 0, (sptr_t) text.c_str ()) ;
  }

  ~SciWindow ()
  {
    if (Window != NULL)
      DestroyWindow (Window) ;
  }

  sptr_t Send (unsigned int message, uptr_t wParam = 0, sptr_t lParam = 0)
  {
    return (SendMessage (Window, message, wParam, lParam)) ;
  }

  sptr_t Start (int line)
  {
    return (Send (SCI_POSITIONFROMLINE, line)) ;
  }

  std::string Rows (bool caretLine, int fadeLines, int *height)
  {
    UnderlayRows rows ;
    int h = -1 ;
    if (!UnderlayMeasureRows (Window, caretLine, fadeLines, &rows, &h))
      return ("(failed)") ;
    if (height != NULL)
      *height = h ;
    return (ShowRows (rows)) ;
  }
} ;

std::string Ranges (int a, int b, int c = 0, int d = 0)
{
  char buffer [80] ;
  if (c == d)
    snprintf (buffer, sizeof (buffer), "[%d,%d)", a, b) ;
  else
    snprintf (buffer, sizeof (buffer), "[%d,%d) [%d,%d)", a, b, c, d) ;
  return (buffer) ;
}

TEST_GROUP (UnderlayMeasureRows)
{
  SciWindow w (60) ;
  if (!CHECK (w.Window != NULL))
    return ;
  int h = (int) w.Send (SCI_TEXTHEIGHT, 0) ;
  if (!CHECK (h > 0))
    return ;
  int screen = (int) w.Send (SCI_LINESONSCREEN) ;
  // with a fade of 2 lines nothing beyond 3 display lines past the view counts: the last document line looked at is
  // the one at display line first + screen + 3
  int lastDoc = screen + 3 ;
  int got = 0 ;

  // the caret alone on line 3, the view at the top: the caret's line, [3h, 4h)
  w.Send (SCI_SETEMPTYSELECTION, w.Start (3) + 2) ;
  CHECK_CONTEXT ("the caret on line 3: its line (h = %d)", h) ;
  CHECK_EQ (w.Rows (true, 2, &got), Ranges (3 * h, 4 * h)) ;
  CHECK_EQ (got, h) ;
  CHECK_CONTEXT ("the caret on line 3, the message pane's way (no caret line): nothing") ;
  CHECK_EQ (w.Rows (false, 2, NULL), std::string ()) ;

  // a stream selection from line 5 (column 2) to line 7 (column 1), the caret at its end: [5h, 8h)
  w.Send (SCI_SETSEL, w.Start (5) + 2, w.Start (7) + 1) ;
  CHECK_CONTEXT ("a selection over lines 5 to 7") ;
  CHECK_EQ (w.Rows (true, 2, NULL), Ranges (5 * h, 8 * h)) ;
  CHECK_CONTEXT ("a selection over lines 5 to 7, the message pane's way") ;
  CHECK_EQ (w.Rows (false, 2, NULL), Ranges (5 * h, 8 * h)) ;
  // the selection made from the end up (the caret at its start): the same rows
  w.Send (SCI_SETSEL, w.Start (7) + 1, w.Start (5) + 2) ;
  CHECK_CONTEXT ("the same selection made upward") ;
  CHECK_EQ (w.Rows (true, 2, NULL), Ranges (5 * h, 8 * h)) ;

  // a selection that ends at the start of line 8 holds nothing of line 8: without the caret's line [5h, 8h); the
  // caret is on line 8, so with it the caret's line joins: [5h, 9h)
  w.Send (SCI_SETSEL, w.Start (5) + 2, w.Start (8)) ;
  CHECK_CONTEXT ("a selection ending at the start of line 8, the message pane's way") ;
  CHECK_EQ (w.Rows (false, 2, NULL), Ranges (5 * h, 8 * h)) ;
  CHECK_CONTEXT ("a selection ending at the start of line 8, the caret there") ;
  CHECK_EQ (w.Rows (true, 2, NULL), Ranges (5 * h, 9 * h)) ;

  // scrolled: the first line in view is 10, the caret on line 9: its line just above the view, [-h, 0)
  w.Send (SCI_SETEMPTYSELECTION, w.Start (9)) ;
  w.Send (SCI_SETFIRSTVISIBLELINE, 10) ;
  CHECK_CONTEXT ("the caret's line just above the view") ;
  CHECK_EQ (w.Rows (true, 2, NULL), Ranges (-h, 0)) ;
  // the caret on line 7, three lines above the view: still within reach (3 lines: fade 2 + 1), [-3h, -2h)
  w.Send (SCI_SETEMPTYSELECTION, w.Start (7)) ;
  w.Send (SCI_SETFIRSTVISIBLELINE, 10) ;
  CHECK_CONTEXT ("the caret's line three lines above the view") ;
  CHECK_EQ (w.Rows (true, 2, NULL), Ranges (-3 * h, -2 * h)) ;
  // the caret on line 6, four above: out of reach, not measured
  w.Send (SCI_SETEMPTYSELECTION, w.Start (6)) ;
  w.Send (SCI_SETFIRSTVISIBLELINE, 10) ;
  CHECK_CONTEXT ("the caret's line four lines above the view: passed over") ;
  CHECK_EQ (w.Rows (true, 2, NULL), std::string ()) ;
  // a selection from line 2 (far above) to line 12: cut at the top of line 7 (display line 10 - 3): [-3h, 3h)
  w.Send (SCI_SETSEL, w.Start (2) + 1, w.Start (12) + 3) ;
  w.Send (SCI_SETFIRSTVISIBLELINE, 10) ;
  CHECK_CONTEXT ("a selection from far above the view, cut 3 lines above it") ;
  CHECK_EQ (w.Rows (false, 2, NULL), Ranges (-3 * h, 3 * h)) ;
  w.Send (SCI_SETFIRSTVISIBLELINE, 0) ;

  // below the view: the caret on the last line within reach, and on the one after it
  w.Send (SCI_SETEMPTYSELECTION, w.Start (lastDoc)) ;
  w.Send (SCI_SETFIRSTVISIBLELINE, 0) ;
  CHECK_CONTEXT ("the caret's line %d, the last within reach below the view (%d on screen)", lastDoc, screen) ;
  CHECK_EQ (w.Rows (true, 2, NULL), Ranges (lastDoc * h, (lastDoc + 1) * h)) ;
  w.Send (SCI_SETEMPTYSELECTION, w.Start (lastDoc + 1)) ;
  w.Send (SCI_SETFIRSTVISIBLELINE, 0) ;
  CHECK_CONTEXT ("the caret's line %d, beyond reach below the view: passed over", lastDoc + 1) ;
  CHECK_EQ (w.Rows (true, 2, NULL), std::string ()) ;
  // a selection from line 2 to line 50: cut at the bottom of the last line within reach
  w.Send (SCI_SETSEL, w.Start (2), w.Start (50) + 2) ;
  w.Send (SCI_SETFIRSTVISIBLELINE, 0) ;
  CHECK_CONTEXT ("a selection reaching far below the view, cut at the bottom of line %d", lastDoc) ;
  CHECK_EQ (w.Rows (false, 2, NULL), Ranges (2 * h, (lastDoc + 1) * h)) ;

  // a rectangular selection over lines 2 to 4: one selection a line; all three rows
  w.Send (SCI_SETEMPTYSELECTION, 0) ;
  w.Send (SCI_SETRECTANGULARSELECTIONANCHOR, w.Start (2) + 1) ;
  w.Send (SCI_SETRECTANGULARSELECTIONCARET, w.Start (4) + 3) ;
  CHECK_CONTEXT ("a rectangular selection over lines 2 to 4 (%d selections)", (int) w.Send (SCI_GETSELECTIONS)) ;
  CHECK_EQ (w.Rows (false, 2, NULL), Ranges (2 * h, 5 * h)) ;
  CHECK_EQ (w.Rows (true, 2, NULL), Ranges (2 * h, 5 * h)) ;

  // two selections, on line 1 and on line 6 (the main one, so the caret's line is 6)
  w.Send (SCI_SETMULTIPLESELECTION, 1) ;
  w.Send (SCI_SETSELECTION, w.Start (1) + 2, w.Start (1)) ;
  w.Send (SCI_ADDSELECTION, w.Start (6) + 3, w.Start (6)) ;
  CHECK_CONTEXT ("two selections, on lines 1 and 6") ;
  CHECK_EQ (w.Rows (false, 2, NULL), Ranges (h, 2 * h, 6 * h, 7 * h)) ;
  CHECK_EQ (w.Rows (true, 2, NULL), Ranges (h, 2 * h, 6 * h, 7 * h)) ;
  // an empty additional selection (a second caret) on line 9 counts through its line in the editor, not in the pane
  w.Send (SCI_SETSELECTION, w.Start (1) + 2, w.Start (1)) ;
  w.Send (SCI_ADDSELECTION, w.Start (9) + 1, w.Start (9) + 1) ;
  w.Send (SCI_SETMAINSELECTION, 0) ;
  CHECK_CONTEXT ("a selection on line 1 and a second caret on line 9") ;
  CHECK_EQ (w.Rows (true, 2, NULL), Ranges (h, 2 * h, 9 * h, 10 * h)) ;
  CHECK_EQ (w.Rows (false, 2, NULL), Ranges (h, 2 * h)) ;
  w.Send (SCI_SETEMPTYSELECTION, 0) ;

  // a wrapped line: all its rows, or with the sub-line highlight the caret's row only
  std::string longLine ;
  for (int i = 0 ; i < 40 ; i++)
    longLine += "word " ;
  w.Send (SCI_SETWRAPMODE, SC_WRAP_WORD) ;
  w.Send (SCI_SETTARGETRANGE, w.Start (3), w.Send (SCI_GETLINEENDPOSITION, 3)) ;
  w.Send (SCI_REPLACETARGET, (uptr_t) -1, (sptr_t) longLine.c_str ()) ;
  // (a window that never paints wraps only when asked to make a line visible, as moving the caret does)
  w.Send (SCI_ENSUREVISIBLE, 59) ;
  int rows3 = (int) w.Send (SCI_WRAPCOUNT, 3) ;
  CHECK_CONTEXT ("the long line wraps (%d rows)", rows3) ;
  CHECK (rows3 >= 3) ;
  w.Send (SCI_SETEMPTYSELECTION, w.Start (3) + 2) ;
  w.Send (SCI_SETFIRSTVISIBLELINE, 0) ;
  CHECK_CONTEXT ("the caret on the wrapped line: all its %d rows", rows3) ;
  CHECK_EQ (w.Rows (true, 2, NULL), Ranges (3 * h, (3 + rows3) * h)) ;
  w.Send (SCI_SETCARETLINEHIGHLIGHTSUBLINE, 1) ;
  CHECK_CONTEXT ("the caret at the start of the wrapped line, the sub-line highlight: its first row") ;
  CHECK_EQ (w.Rows (true, 2, NULL), Ranges (3 * h, 4 * h)) ;
  w.Send (SCI_SETEMPTYSELECTION, w.Send (SCI_GETLINEENDPOSITION, 3)) ;
  CHECK_CONTEXT ("the caret at the end of the wrapped line, the sub-line highlight: its last row") ;
  CHECK_EQ (w.Rows (true, 2, NULL), Ranges ((2 + rows3) * h, (3 + rows3) * h)) ;
  w.Send (SCI_SETCARETLINEHIGHLIGHTSUBLINE, 0) ;
  // the line after the wrapped one is lower by its extra rows: line 4 at (3 + rows3) h
  w.Send (SCI_SETEMPTYSELECTION, w.Start (4)) ;
  CHECK_CONTEXT ("the line after the wrapped one") ;
  CHECK_EQ (w.Rows (true, 2, NULL), Ranges ((3 + rows3) * h, (4 + rows3) * h)) ;

  CHECK_CONTEXT ("no Scintilla window: false") ;
  UnderlayRows rows ;
  int height = 0 ;
  CHECK (!UnderlayMeasureRows (NULL, true, 2, &rows, &height)) ;
}

// What one measurement costs: one selection, and a thousand (one on each of a thousand lines), printed. Not a check:
// it depends on the machine.
TEST_GROUP (UnderlayMeasureRowsCost)
{
  SciWindow w (1200) ;
  if (!CHECK (w.Window != NULL))
    return ;
  LARGE_INTEGER frequency ;
  LARGE_INTEGER start ;
  LARGE_INTEGER end ;
  QueryPerformanceFrequency (&frequency) ;
  UnderlayRows rows ;
  int h = 0 ;
  const int times = 200 ;
  double us [2] = { 0, 0 } ;
  for (int pass = 0 ; pass < 2 ; pass++)
  {
    if (pass == 0)
      w.Send (SCI_SETSEL, w.Start (3) + 1, w.Start (3) + 4) ;
    else
    {
      w.Send (SCI_SETMULTIPLESELECTION, 1) ;
      w.Send (SCI_SETSELECTION, w.Start (0) + 4, w.Start (0) + 1) ;
      for (int i = 1 ; i < 1000 ; i++)
        w.Send (SCI_ADDSELECTION, w.Start (i) + 4, w.Start (i) + 1) ;
    }
    UnderlayMeasureRows (w.Window, true, 2, &rows, &h) ;     // (once before, so that the lines are laid out)
    QueryPerformanceCounter (&start) ;
    for (int i = 0 ; i < times ; i++)
      UnderlayMeasureRows (w.Window, true, 2, &rows, &h) ;
    QueryPerformanceCounter (&end) ;
    us [pass] = (double) (end.QuadPart - start.QuadPart) * 1e6 / (double) frequency.QuadPart / times ;
  }
  CHECK_CONTEXT ("a thousand selections: %d of them", (int) w.Send (SCI_GETSELECTIONS)) ;
  CHECK_EQ ((int) w.Send (SCI_GETSELECTIONS), 1000) ;
  // the thousand on adjacent lines make one range from the top of the view to the last line within reach
  int lastDoc = (int) w.Send (SCI_LINESONSCREEN) + 3 ;
  CHECK_CONTEXT ("a thousand selections: one range, got %s", ShowRows (rows).c_str ()) ;
  CHECK_EQ (ShowRows (rows), Ranges (0, (lastDoc + 1) * h)) ;
  printf ("     UnderlayMeasureRows: one selection %.1f us, a thousand selections %.1f us a measurement\n", us [0], us [1]) ;
}

//------------------------------------------------------------------------------------------------------------------------
// The strength

TEST_GROUP (UnderlayAlpha)
{
  // 255 * s / 100, rounded: 25 -> 63.75 -> 64, 40 -> 102, 75 -> 191.25 -> 191, 50 -> 127.5 -> 128, 1 -> 2.55 -> 3,
  // 2 -> 5.1 -> 5; outside 0 to 100 clamped
  static const int alpha [] [2] = { { 0, 0 }, { 25, 64 }, { 40, 102 }, { 75, 191 }, { 100, 255 }, { 50, 128 },
                                    { 1, 3 }, { 2, 5 }, { -5, 0 }, { 150, 255 } } ;
  for (size_t i = 0 ; i < sizeof (alpha) / sizeof (alpha [0]) ; i++)
  {
    CHECK_CONTEXT ("strength %d", alpha [i] [0]) ;
    CHECK_EQ (UnderlayAlpha (alpha [i] [0]), alpha [i] [1]) ;
  }
}

//------------------------------------------------------------------------------------------------------------------------
// The strength across a picture beside the text

struct ColumnCase
{
  const char  *Name ;
  int         Strength ;
  int         Width ;
  int         Edge ;
  bool        Strong ;
  int         Column ;
  int         Alpha ;
} ;

// Worked by hand from pvunderlay.h. With Width 100 the positions are P = 1000 j, 160 Width = 16000, 1000 Width =
// 100000; strengths in hundredths of a percent; the alpha is 255 S / 10000, rounded.
TEST_GROUP (UnderlayColumnAlphas)
{
  static const ColumnCase cases [] =
  {
    // a = 20, the text edge inside the picture: Edge 40, E = 40000; Q = smaller of 40000 + 25000 and 99900 = 65000;
    // points (0, 280) (16000, 2000) (40000, 2000) (65000, 5800) (100000, 6600)
    { "edge inside: the left edge, 0.14 a",          20, 100, 40, true,  0,  7 },     // 255 * 280 / 10000 = 7.14
    { "edge inside: the fade",                       20, 100, 40, true,  8,  29 },    // 280 + 1720 * 8000 / 16000 = 1140: 29.07
    { "edge inside: a at 0.16",                      20, 100, 40, true,  16, 51 },    // 2000: 51.0
    { "edge inside: a over the text",                20, 100, 40, true,  30, 51 },
    { "edge inside: a at the edge",                  20, 100, 40, true,  40, 51 },
    { "edge inside: rising right of the text",       20, 100, 40, true,  50, 90 },    // 2000 + 3800 * 10000 / 25000 = 3520: 89.76
    { "edge inside: 2.9 a at the edge + 0.25",       20, 100, 40, true,  65, 148 },   // 5800: 147.9
    { "edge inside: toward 3.3 a",                   20, 100, 40, true,  80, 157 },   // 5800 + 800 * 15000 / 35000 = 6142.86: 156.6
    { "edge inside: the last column",                20, 100, 40, true,  99, 168 },   // 5800 + 800 * 34000 / 35000 = 6577.14: 167.7
    // the text edge left of the picture: Edge -30, E made 16000; Q = 41000; points (0, 280) (16000, 2000) (16000,
    // 2000) (41000, 5800) (100000, 6600)
    { "edge left: a at 0.16",                        20, 100, -30, true, 16, 51 },
    { "edge left: rising from 0.16",                 20, 100, -30, true, 20, 67 },    // 2000 + 3800 * 4000 / 25000 = 2608: 66.5
    { "edge left: 2.9 a at 0.41",                    20, 100, -30, true, 41, 148 },
    { "edge left: the last column",                  20, 100, -30, true, 99, 168 },   // 5800 + 800 * 58000 / 59000 = 6586.4: 167.95
    { "edge left: the fade unchanged",               20, 100, -30, true, 8,  29 },
    // the text edge beyond 0.97 of the picture: Edge 98, E = 98000 >= 97000: no stronger part
    { "edge beyond 0.97: the last column is a",      20, 100, 98, true,  99, 51 },
    { "edge beyond 0.97: right of the edge is a",    20, 100, 98, true,  98, 51 },
    { "edge beyond 0.97: the fade",                  20, 100, 98, true,  0,  7 },
    // just below 0.97: Edge 96, E = 96000; Q = 99900; at j = 99 (P 99000): 2000 + 3800 * 3000 / 3900 = 4923.08: 125.5
    { "edge at 0.96: still a stronger part",         20, 100, 96, true,  99, 126 },
    // the text edge beyond the picture: E made 100000
    { "edge beyond the picture",                     20, 100, 150, true, 99, 51 },
    // the caps: a = 40, 290 a = 11600 and 330 a = 13200 made 10000; points (0, 560) (16000, 4000) (40000, 4000)
    // (65000, 10000) (100000, 10000)
    { "caps: 2.9 a capped at 100",                   40, 100, 40, true,  65, 255 },
    { "caps: 3.3 a capped at 100",                   40, 100, 40, true,  99, 255 },
    { "caps: rising to the cap",                     40, 100, 40, true,  50, 163 },   // 4000 + 6000 * 10000 / 25000 = 6400: 163.2
    { "caps: the left edge",                         40, 100, 40, true,  0,  14 },    // 560: 14.28
    // the message pane's form (not Strong): a from 0.16 to the right edge
    { "message pane: a right of the edge",           20, 100, 40, false, 65, 51 },
    { "message pane: a at the last column",          20, 100, 40, false, 99, 51 },
    { "message pane: the fade",                      20, 100, 40, false, 8,  29 },
    // strength clamped: 150 counts as 100 (14 a = 1400: 35.7), -5 as 0
    { "a strength above 100: the left edge",         150, 100, 40, true, 0,  36 },
    { "a strength above 100: a",                     150, 100, 40, true, 30, 255 },
    { "a strength below 0",                          -5, 100, 40, true,  70, 0 },
    // Width 7, a = 50, Edge 100: E made 7000 = 1000 Width, not below 970 Width: points (0, 700) (1120, 5000) (7000,
    // 5000) (7000, 5000)
    { "width 7: the fade",                           50, 7, 100, true,   1,  116 },   // 700 + 4300 * 1000 / 1120 = 4539.29: 115.75
    { "width 7: a half rounds up",                   50, 7, 100, true,   2,  128 },   // 5000: 127.5
    { "width 7: the last column",                    50, 7, 100, true,   6,  128 },
    // Width 1: the one column at P 0
    { "width 1",                                     20, 1, 0, true,     0,  7 },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    const ColumnCase &c = cases [i] ;
    std::vector<unsigned char> alphas ((size_t) c.Width, 0xAB) ;
    UnderlayColumnAlphas (c.Strength, c.Width, c.Edge, c.Strong, &alphas [0]) ;
    CHECK_CONTEXT ("%s: strength %d, width %d, edge %d, column %d", c.Name, c.Strength, c.Width, c.Edge, c.Column) ;
    CHECK_EQ ((int) alphas [c.Column], c.Alpha) ;
  }

  // the strength never falls from left to right, in every case above
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    const ColumnCase &c = cases [i] ;
    std::vector<unsigned char> alphas ((size_t) c.Width) ;
    UnderlayColumnAlphas (c.Strength, c.Width, c.Edge, c.Strong, &alphas [0]) ;
    bool rising = true ;
    for (int j = 1 ; j < c.Width ; j++)
      rising = rising && alphas [j] >= alphas [j - 1] ;
    CHECK_CONTEXT ("%s: no column weaker than the one left of it", c.Name) ;
    CHECK (rising) ;
  }

  // nothing written for no width
  unsigned char one = 0xAB ;
  UnderlayColumnAlphas (20, 0, 40, true, &one) ;
  CHECK_CONTEXT ("width 0: nothing written") ;
  CHECK_EQ ((int) one, 0xAB) ;
}

TEST_GROUP (UnderlayFadeColumns)
{
  // a 4x2 picture of distinct colors in a client area 120x2 whose text area starts at 10: the area is 110x2; Fit:
  // 2 * 4 = 8 <= 110 * 2: 2 high, 4 * 2 / 2 = 4 wide (1:1); at the right its left is 110 - 4 = 106, so the picture is at
  // (116, 0) to (120, 2)
  static const unsigned char rgb [] =
  {
    10, 20, 30,   40, 50, 60,   70, 80, 90,   100, 110, 120,
    11, 21, 31,   41, 51, 61,   71, 81, 91,   101, 111, 121,
  } ;
  Picture p (4, 2, rgb) ;
  UnderlayImage fit ;
  UnderlayImage right ;
  CHECK_CONTEXT ("prepared at the right") ;
  CHECK (UnderlayPrepare (&right, 120, 2, R (10, 0, 120, 2), R (10, 0, 120, 2), &p.Bits [0], 4, 2, UnderlaySize::Fit, upoRight, 51)) ;
  CHECK_CONTEXT ("at the right: the picture at %s", Show (right.Picture).c_str ()) ;
  CHECK (Same (right.Picture, R (116, 0, 120, 2))) ;
  CHECK_CONTEXT ("prepared in the middle") ;
  CHECK (UnderlayPrepare (&fit, 120, 2, R (10, 0, 120, 2), R (10, 0, 120, 2), &p.Bits [0], 4, 2, UnderlaySize::Fit, upoMiddle, 51)) ;
  // the prepared image itself is the one in the middle, byte for byte, apart from where it is: one alpha everywhere
  CHECK_CONTEXT ("at the right: the same bytes as in the middle (the strength across it comes after)") ;
  CHECK (right.Pixels == fit.Pixels) ;

  // the text edge at client x 117 (one column into the picture), a = 20, the editor: Width 4, Edge 117 - 116 = 1: E =
  // 1000, at least 640 (160 Width) and below 3880 (970 Width): Q = smaller of 1000 + 1000 and 3996 = 2000; points (0,
  // 280) (640, 2000) (1000, 2000) (2000, 5800) (4000, 6600). Columns: P 0: 280 -> 7.14 -> 7; P 1000: 2000 -> 51;
  // P 2000: 5800 -> 147.9 -> 148; P 3000: 5800 + 800 * 1000 / 2000 = 6200 -> 158.1 -> 158
  UnderlayFadeColumns (&right, 20, 117, true) ;
  static const int want [4] = { 7, 51, 148, 158 } ;
  bool colorsKept = true ;
  bool alphas = true ;
  for (int y = 0 ; y < 2 ; y++)
    for (int x = 0 ; x < 4 ; x++)
    {
      size_t at = ((size_t) y * 4 + x) * 4 ;
      colorsKept = colorsKept && right.Pixels [at] == fit.Pixels [at] && right.Pixels [at + 1] == fit.Pixels [at + 1] &&
                   right.Pixels [at + 2] == fit.Pixels [at + 2] ;
      alphas = alphas && right.Pixels [at + 3] == want [x] ;
    }
  CHECK_CONTEXT ("faded: red, green and blue unchanged") ;
  CHECK (colorsKept) ;
  CHECK_CONTEXT ("faded: each column's alpha (7, 51, 148, 158) in both rows") ;
  CHECK (alphas) ;
  CHECK_CONTEXT ("faded: column 2's alpha") ;
  CHECK_EQ ((int) right.Pixels [11], 148) ;

  // no picture: nothing done
  UnderlayImage none ;
  UnderlayFadeColumns (&none, 20, 0, true) ;
  CHECK_CONTEXT ("no picture: nothing done") ;
  CHECK (none.Pixels.empty () && UnderlayEmpty (none.Picture)) ;
}

// the four alphas of an image's first row and of its second (two columns: the first two of each), as text
std::string ShowAlphas (const UnderlayImage &image)
{
  std::string s ;
  char        buffer [16] ;

  for (size_t i = 3 ; i < image.Pixels.size () ; i += 4)
  {
    snprintf (buffer, sizeof (buffer), "%s%d", i > 3 ? " " : "", image.Pixels [i]) ;
    s += buffer ;
  }
  return (s) ;
}

TEST_GROUP (UnderlayFadeColumnsPart)
{
  // the picture of the group above: 4x2 at (116, 0) to (120, 2) of a place (10, 0) to (120, 2); with the text edge at
  // 117 and a = 20 its four columns have the alphas 7, 51, 148 and 158
  static const unsigned char rgb [] =
  {
    10, 20, 30,   40, 50, 60,   70, 80, 90,   100, 110, 120,
    11, 21, 31,   41, 51, 61,   71, 81, 91,   101, 111, 121,
  } ;
  Picture p (4, 2, rgb) ;
  UnderlayRect place = R (10, 0, 120, 2) ;

  // a window that holds the picture's first two columns only (its client area ends at 118): they have the alphas of
  // the first two columns of the whole picture, not those of a picture two columns wide
  UnderlayImage first ;
  CHECK_CONTEXT ("the first two columns: prepared") ;
  CHECK (UnderlayPrepare (&first, 118, 2, R (10, 0, 118, 2), place, &p.Bits [0], 4, 2, UnderlaySize::Fit, upoRight, 51)) ;
  UnderlayFadeColumns (&first, 20, 117, true) ;
  CHECK_CONTEXT ("the first two columns: held %s", Show (first.Picture).c_str ()) ;
  CHECK (Same (first.Picture, R (116, 0, 118, 2))) ;
  CHECK_CONTEXT ("the first two columns: alphas 7 51 in both rows (got %s)", ShowAlphas (first).c_str ()) ;
  CHECK (ShowAlphas (first) == "7 51 7 51") ;
  CHECK_CONTEXT ("the first two columns: red, green and blue unchanged") ;
  CHECK (first.Pixels.size () == 16 && first.Pixels [0] == 10 && first.Pixels [1] == 20 && first.Pixels [2] == 30 &&
         first.Pixels [4] == 40 && first.Pixels [8] == 11 && first.Pixels [12] == 41) ;

  // a window whose text area starts at the picture's third column holds its last two: alphas 148 and 158
  UnderlayImage last ;
  CHECK_CONTEXT ("the last two columns: prepared") ;
  CHECK (UnderlayPrepare (&last, 120, 2, R (118, 0, 120, 2), place, &p.Bits [0], 4, 2, UnderlaySize::Fit, upoRight, 51)) ;
  UnderlayFadeColumns (&last, 20, 117, true) ;
  CHECK_CONTEXT ("the last two columns: held %s", Show (last.Picture).c_str ()) ;
  CHECK (Same (last.Picture, R (118, 0, 120, 2))) ;
  CHECK_CONTEXT ("the last two columns: alphas 148 158 in both rows (got %s)", ShowAlphas (last).c_str ()) ;
  CHECK (ShowAlphas (last) == "148 158 148 158") ;

  // the alphas are set from the strength each time, not from what they were
  UnderlayImage whole ;
  CHECK_CONTEXT ("the whole picture: prepared") ;
  CHECK (UnderlayPrepare (&whole, 120, 2, R (10, 0, 120, 2), place, &p.Bits [0], 4, 2, UnderlaySize::Fit, upoRight, 51)) ;
  UnderlayFadeColumns (&whole, 60, 117, true) ;
  UnderlayFadeColumns (&whole, 20, 117, true) ;
  CHECK_CONTEXT ("another strength before: alphas 7 51 148 158 in both rows (got %s)", ShowAlphas (whole).c_str ()) ;
  CHECK (ShowAlphas (whole) == "7 51 148 158 7 51 148 158") ;
}

//------------------------------------------------------------------------------------------------------------------------
// Another strength in an image that is prepared already

TEST_GROUP (UnderlaySetAlpha)
{
  std::vector<unsigned char> rgb = Varied (16, 10) ;
  Picture p (16, 10, &rgb [0]) ;
  const UnderlayRect area = R (20, 0, 100, 60) ;
  const UnderlayRect place = R (20, 0, 100, 100) ;
  UnderlayImage image ;
  UnderlayImage want ;
  CHECK_CONTEXT ("prepared with an alpha of 40, and with one of 200") ;
  CHECK (UnderlayPrepare (&image, 100, 60, area, place, &p.Bits [0], 16, 10, UnderlaySize::Fit, upoRight, 40)) ;
  CHECK (UnderlayPrepare (&want, 100, 60, area, place, &p.Bits [0], 16, 10, UnderlaySize::Fit, upoRight, 200)) ;
  CHECK (image.Pixels != want.Pixels) ;
  UnderlaySetAlpha (&image, 200) ;
  CHECK_CONTEXT ("200 set in the first: byte for byte the second") ;
  CHECK (image.Pixels == want.Pixels) ;

  // the strength across the picture, and one strength everywhere again
  UnderlayFadeColumns (&image, 20, 60, true) ;
  CHECK_CONTEXT ("the strength across the picture: another image") ;
  CHECK (image.Pixels != want.Pixels) ;
  UnderlaySetAlpha (&image, 200) ;
  CHECK_CONTEXT ("200 everywhere again") ;
  CHECK (image.Pixels == want.Pixels) ;

  UnderlayImage none ;
  UnderlaySetAlpha (&none, 200) ;
  UnderlaySetAlpha (NULL, 200) ;
  CHECK_CONTEXT ("no picture: nothing done") ;
  CHECK (none.Pixels.empty () && UnderlayEmpty (none.Picture)) ;
}

TEST_GROUP (UnderlayPreparedFor)
{
  std::vector<unsigned char> rgb = Varied (16, 10) ;
  Picture p (16, 10, &rgb [0]) ;
  const UnderlayRect area = R (20, 0, 100, 60) ;
  const UnderlayRect place = R (20, 0, 100, 100) ;
  UnderlayImage image ;
  CHECK_CONTEXT ("an image that was never prepared is prepared for nothing") ;
  CHECK (!UnderlayPreparedFor (image, 0, 0, R (0, 0, 0, 0), R (0, 0, 0, 0), UnderlaySize::Fit, upoTopLeft)) ;
  CHECK (UnderlayPrepare (&image, 100, 60, area, place, &p.Bits [0], 16, 10, UnderlaySize::Fit, upoRight, 40)) ;
  CHECK_CONTEXT ("what it was prepared for") ;
  CHECK (UnderlayPreparedFor (image, 100, 60, area, place, UnderlaySize::Fit, upoRight)) ;
  UnderlaySetAlpha (&image, 200) ;
  CHECK_CONTEXT ("another strength does not change that") ;
  CHECK (UnderlayPreparedFor (image, 100, 60, area, place, UnderlaySize::Fit, upoRight)) ;
  // every one of the others makes it another image
  CHECK_CONTEXT ("another width of the window") ;
  CHECK (!UnderlayPreparedFor (image, 101, 60, area, place, UnderlaySize::Fit, upoRight)) ;
  CHECK_CONTEXT ("another height of the window") ;
  CHECK (!UnderlayPreparedFor (image, 100, 61, area, place, UnderlaySize::Fit, upoRight)) ;
  CHECK_CONTEXT ("another text area") ;
  CHECK (!UnderlayPreparedFor (image, 100, 60, R (21, 0, 100, 60), place, UnderlaySize::Fit, upoRight)) ;
  CHECK_CONTEXT ("another place") ;
  CHECK (!UnderlayPreparedFor (image, 100, 60, area, R (20, 0, 100, 101), UnderlaySize::Fit, upoRight)) ;
  CHECK_CONTEXT ("another size") ;
  CHECK (!UnderlayPreparedFor (image, 100, 60, area, place, UnderlaySize::Actual, upoRight)) ;
  CHECK_CONTEXT ("another position") ;
  CHECK (!UnderlayPreparedFor (image, 100, 60, area, place, UnderlaySize::Fit, upoMiddle)) ;
  // an image with nothing to show is prepared all the same: the picture does not reach into this window
  CHECK_CONTEXT ("the picture outside the window") ;
  CHECK (!UnderlayPrepare (&image, 100, 60, area, R (20, 60, 100, 160), &p.Bits [0], 16, 10, UnderlaySize::Fit, upoRight, 40)) ;
  CHECK (UnderlayPreparedFor (image, 100, 60, area, R (20, 60, 100, 160), UnderlaySize::Fit, upoRight)) ;
  // one for which there was no memory is not: the next paint tries it again. (4 TB, which no machine gives.)
  const UnderlayRect huge = R (0, 0, 1000000, 1000000) ;
  CHECK_CONTEXT ("no memory for the image") ;
  CHECK (!UnderlayPrepare (&image, 1000000, 1000000, huge, huge, &p.Bits [0], 16, 10, UnderlaySize::Fill, upoMiddle, 40)) ;
  CHECK (UnderlayEmpty (image.Picture)) ;
  CHECK (!UnderlayPreparedFor (image, 1000000, 1000000, huge, huge, UnderlaySize::Fill, upoMiddle)) ;
}

// ms since start
double Since (const LARGE_INTEGER &start)
{
  LARGE_INTEGER frequency ;
  LARGE_INTEGER now ;

  QueryPerformanceCounter (&now) ;
  QueryPerformanceFrequency (&frequency) ;
  return ((double) (now.QuadPart - start.QuadPart) * 1e3 / (double) frequency.QuadPart) ;
}

// What one step of the strength costs with a picture of 3840x2160 in a window of that size, whose text begins at 60 and
// ends before a scroll bar at 3810: the picture prepared anew for it (scaled), only its alphas set, the limits found and
// kept for a white text on black, and the rows of the whole window copied as a paint asks for them. The times are
// printed; the checks say that both ways give one image.
TEST_GROUP (UnderlayStrengthCost)
{
  struct CostCase
  {
    const char    *Name ;
    UnderlaySize  Size ;
    int           Position ;
  } ;
  static const CostCase cases [] =
  {
    { "fit in the middle",    UnderlaySize::Fit,    upoMiddle },
    { "fit at the right",     UnderlaySize::Fit,    upoRight },
    { "fill in the middle",   UnderlaySize::Fill,   upoMiddle },
    { "actual at the right",  UnderlaySize::Actual, upoRight },
  } ;
  const int                   w = 3840 ;
  const int                   h = 2160 ;
  const UnderlayRect          area = R (60, 0, 3810, h) ;
  std::vector<unsigned char>  bits (UnderlayRowBytes (w) * h) ;

  for (size_t i = 0 ; i < bits.size () ; i++)
    bits [i] = (unsigned char) (i * 7 + i / 977) ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    const CostCase &c = cases [i] ;
    bool beside = UnderlayBesideText (c.Size, c.Position) ;
    UnderlayImage image ;
    UnderlayImage want ;
    LARGE_INTEGER start ;
    CHECK_CONTEXT ("%s: prepared", c.Name) ;
    CHECK (UnderlayPrepare (&image, w, h, area, area, &bits [0], w, h, c.Size, c.Position, 64)) ;
    QueryPerformanceCounter (&start) ;
    UnderlayPrepare (&want, w, h, area, area, &bits [0], w, h, c.Size, c.Position, 191) ;
    if (beside)
      UnderlayFadeColumns (&want, 75, 1500, true) ;
    double anew = Since (start) ;
    QueryPerformanceCounter (&start) ;
    if (beside)
      UnderlayFadeColumns (&image, 75, 1500, true) ;
    else
      UnderlaySetAlpha (&image, 191) ;
    double again = Since (start) ;
    CHECK_CONTEXT ("%s: the alphas set, the same image as prepared anew", c.Name) ;
    CHECK (image.Pixels == want.Pixels) ;
    UnderlayLimits limits ;
    QueryPerformanceCounter (&start) ;
    UnderlayFindLimits (&limits, RGB (255, 255, 255), RGB (0, 0, 0), 3.0) ;
    double found = Since (start) ;
    QueryPerformanceCounter (&start) ;
    size_t weaker = UnderlayKeepLimits (&image, limits, beside ? 191 : 255) ;
    double kept = Since (start) ;
    CHECK_CONTEXT ("%s: the bright pixels weaker: %d", c.Name, (int) weaker) ;
    CHECK (weaker > 100000) ;
    std::vector<unsigned char> row ((size_t) (area.Right - area.Left) * 20 * 4) ;
    QueryPerformanceCounter (&start) ;
    for (int y = 0 ; y < h ; y += 20)
      UnderlayCopyRows (image, R (area.Left, y, area.Right, y + 20), &row [0]) ;
    double copied = Since (start) ;
    printf ("     UnderlayStrengthCost: %s: prepared anew %.1f ms, only the strength %.1f ms, the limits found %.1f ms and kept %.1f ms, "
            "the rows copied %.1f ms\n", c.Name, anew, again, found, kept, copied) ;
  }
}

//------------------------------------------------------------------------------------------------------------------------
// The room a text would have were its window taller

struct TallerCase
{
  const char    *Name ;
  UnderlayBars  Bars ;                // client width and height, bars shown (vertical, horizontal), their sizes, bars
                                      // allowed, lines, line height, scroll width, margins
  int           Room ;
  int           Width ;
  int           Height ;
} ;

TEST_GROUP (UnderlayTallerClient)
{
  // A window whose client area is 583 x 400 beside a vertical scroll bar 17 wide (a horizontal one would be 17 high),
  // its lines 16 high, its text area 40 narrower than its client area. Made 100 taller it has 600 x 500 to share:
  // with no bar, 31 whole lines (500 / 16 = 31.25) and a text area 560 wide; under a horizontal bar 483 high, 30 whole
  // lines (30.19); beside a vertical bar 583 wide, a text area of 543.
  static const TallerCase cases [] =
  {
    { "no room added: as it is",
      { 583, 400, true, false, 17, 17, true, true, 30, 16, 300, 40 }, 0, 583, 400 },
    { "less than no room: as it is",
      { 583, 400, true, false, 17, 17, true, true, 30, 16, 300, 40 }, -20, 583, 400 },
    { "30 lines fit in the taller window: the vertical bar goes, and the client area is wider",
      { 583, 400, true, false, 17, 17, true, true, 30, 16, 300, 40 }, 100, 600, 500 },
    { "31 lines just fit",
      { 583, 400, true, false, 17, 17, true, true, 31, 16, 300, 40 }, 100, 600, 500 },
    { "32 lines do not: the bar stays",
      { 583, 400, true, false, 17, 17, true, true, 32, 16, 300, 40 }, 100, 583, 500 },
    { "a line as wide as the text area: a horizontal bar, under which 30 lines still fit",
      { 583, 400, true, false, 17, 17, true, true, 30, 16, 560, 40 }, 100, 600, 483 },
    { "a line one pixel narrower: no horizontal bar",
      { 583, 400, true, false, 17, 17, true, true, 30, 16, 559, 40 }, 100, 600, 500 },
    { "the horizontal bar brings the vertical one on: 31 lines do not fit in 483",
      { 583, 400, true, false, 17, 17, true, true, 31, 16, 560, 40 }, 100, 583, 483 },
    { "the vertical bar brings the horizontal one on: a line of 550 fits in 560 and not in 543",
      { 583, 400, true, false, 17, 17, true, true, 32, 16, 550, 40 }, 100, 583, 483 },
    { "both bars shown now, neither needed in the taller window: both go",
      { 583, 400, true, true, 17, 17, true, true, 30, 16, 550, 40 }, 100, 600, 517 },
    { "both bars shown now and both still needed: as it is, the room higher",
      { 583, 400, true, true, 17, 17, true, true, 100, 16, 900, 40 }, 50, 583, 450 },
    { "no vertical bar allowed",
      { 600, 400, false, false, 17, 17, false, true, 1000, 16, 300, 40 }, 100, 600, 500 },
    { "no horizontal bar allowed (word wrap)",
      { 583, 400, true, false, 17, 17, true, false, 30, 16, 5000, 40 }, 100, 600, 500 },
    { "no line height: as it is, the room higher",
      { 583, 400, true, false, 17, 17, true, true, 30, 0, 300, 40 }, 100, 583, 500 },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    const TallerCase &c = cases [i] ;
    int w = -1 ;
    int h = -1 ;
    UnderlayTallerClient (c.Bars, c.Room, &w, &h) ;
    CHECK_CONTEXT ("%s: %d x %d (got %d x %d)", c.Name, c.Width, c.Height, w, h) ;
    CHECK (w == c.Width && h == c.Height) ;
  }
}

struct WidestCase
{
  const char  *Name ;
  const char  *Text ;
  int         TabWidth ;
  bool        Utf8 ;
  size_t      Count ;
  const char  *Want ;                               // "line:columns line:columns ...", most first
} ;

std::string ShowLines (const std::vector<UnderlayLineColumns> &lines)
{
  std::string s ;
  char        buffer [40] ;

  for (size_t i = 0 ; i < lines.size () ; i++)
  {
    snprintf (buffer, sizeof (buffer), "%s%u:%u", i > 0 ? " " : "", (unsigned) lines [i].Line, (unsigned) lines [i].Columns) ;
    s += buffer ;
  }
  return (s) ;
}

TEST_GROUP (UnderlayWidestLines)
{
  static const WidestCase cases [] =
  {
    // line 0 "a\tb": a 1, the tab to 4, b 5; line 1 "longer line" 11; line 2 "x" 1; after the last "\r" line 3, empty
    { "the two widest",                  "a\tb\r\nlonger line\nx\r",  4, false, 2, "1:11 0:5" },
    { "all lines, most first",           "a\tb\r\nlonger line\nx\r",  4, false, 9, "1:11 0:5 2:1 3:0" },
    // two tabs of 8 then x: 8, 16, 17
    { "tabs",                            "\t\tx",                     8, false, 1, "0:17" },
    // a tab just after 3 columns of a tab width of 4 goes to 4; at 4 it goes to 8
    { "a tab at a stop",                 "abcd\tx\nabc\tx",           4, false, 2, "0:9 1:5" },
    { "a tab width of 0 counts 1",       "\t\t",                      0, false, 1, "0:2" },
    // e acute twice in UTF-8 (C3 A9 C3 A9): 2 characters; in another code page 4
    { "UTF-8 continuation bytes",        "\xC3\xA9\xC3\xA9",          4, true,  1, "0:2" },
    { "bytes of another code page",      "\xC3\xA9\xC3\xA9",          4, false, 1, "0:4" },
    // equals: the lower line first, and a later equal line does not displace a kept one
    { "equals: the lower line first",    "ab\ncd\nef",                4, false, 2, "0:2 1:2" },
    { "a later wider line comes in",     "ab\ncd\nefg",               4, false, 2, "2:3 0:2" },
    // "\r\n" is one line end, "\r\r" two
    { "CR LF one end, CR CR two",        "a\r\nb\r\rcc",              4, false, 9, "3:2 0:1 1:1 2:0" },
    { "an empty text: one empty line",   "",                          4, false, 3, "0:0" },
    { "a count of 0",                    "abc",                       4, false, 0, "" },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    const WidestCase &c = cases [i] ;
    std::vector<UnderlayLineColumns> lines ;
    UnderlayWidestLines (c.Text, strlen (c.Text), c.TabWidth, c.Utf8, c.Count, &lines) ;
    std::string got = ShowLines (lines) ;
    CHECK_CONTEXT ("%s: got \"%s\"", c.Name, got.c_str ()) ;
    CHECK_EQ (got, std::string (c.Want)) ;
  }
  // the length is the text's: a line end after it is not read
  std::vector<UnderlayLineColumns> lines ;
  UnderlayWidestLines ("abc\ndefgh", 3, 4, false, 5, &lines) ;
  CHECK_CONTEXT ("only Length bytes read") ;
  CHECK_EQ (ShowLines (lines), std::string ("0:3")) ;
}

//------------------------------------------------------------------------------------------------------------------------
// The limits that keep the text readable

// WCAG 2's relative luminance of a color, and the contrast ratio of two such, worked out here by themselves
double LightOf (int red, int green, int blue)
{
  const int     values [3] = { red, green, blue } ;
  const double  weights [3] = { 0.2126, 0.7152, 0.0722 } ;
  double        light = 0.0 ;

  for (int i = 0 ; i < 3 ; i++)
  {
    const double v = values [i] / 255.0 ;
    light += weights [i] * (v <= 0.03928 ? v / 12.92 : pow ((v + 0.055) / 1.055, 2.4)) ;
  }
  return (light) ;
}

double LightOf (COLORREF c)
{
  return (LightOf (GetRValue (c), GetGValue (c), GetBValue (c))) ;
}

double RatioOf (double a, double b)
{
  return (a > b ? (a + 0.05) / (b + 0.05) : (b + 0.05) / (a + 0.05)) ;
}

// what Scintilla shows for a pixel with this alpha over its background: one channel of it, and the light of all three
int Shown (int pixel, int back, int alpha)
{
  return ((pixel * alpha + back * (255 - alpha) + 127) / 255) ;
}

double LightShown (const unsigned char *pixel, COLORREF back, int alpha)
{
  return (LightOf (Shown (pixel [0], GetRValue (back), alpha), Shown (pixel [1], GetGValue (back), alpha), Shown (pixel [2], GetBValue (back), alpha))) ;
}

// an image of one row of these colors, all with one alpha
UnderlayImage RowOf (const std::vector<COLORREF> &colors, int alpha)
{
  UnderlayImage image ;

  image.Placed = image.Picture = R (0, 0, (int) colors.size (), 1) ;
  for (COLORREF c : colors)
  {
    const unsigned char pixel [4] = { GetRValue (c), GetGValue (c), GetBValue (c), (unsigned char) alpha } ;
    image.Pixels.insert (image.Pixels.end (), pixel, pixel + 4) ;
  }
  return (image) ;
}

// colors from all over the cube: every 15th value of red, green and blue
std::vector<COLORREF> AllColors (void)
{
  std::vector<COLORREF> colors ;

  for (int r = 0 ; r < 256 ; r += 15)
    for (int g = 0 ; g < 256 ; g += 15)
      for (int b = 0 ; b < 256 ; b += 15)
        colors.push_back (RGB (r, g, b)) ;
  return (colors) ;
}

// its alphas after the limits for a text on a background have been kept, and what that returned
std::vector<int> Kept (const std::vector<COLORREF> &colors, int alpha, COLORREF text, COLORREF back, double contrast, size_t *weaker = NULL)
{
  UnderlayImage     image = RowOf (colors, alpha) ;
  UnderlayLimits    limits ;
  std::vector<int>  alphas ;

  UnderlayFindLimits (&limits, text, back, contrast) ;
  const size_t n = UnderlayKeepLimits (&image, limits, 255) ;
  if (weaker != NULL)
    *weaker = n ;
  for (size_t i = 0 ; i < colors.size () ; i++)
    alphas.push_back (image.Pixels [i * 4 + 3]) ;
  return (alphas) ;
}

struct LimitCase
{
  const char  *Name ;
  COLORREF    Text ;
  COLORREF    Back ;
  double      MinContrast ;
  int         Limit ;                 // in percent, rounded down; 100: none
} ;

// The color with the smallest limit, at a strength of 100: it has just its limit, which is between these percents and the next. Worked out from the
// rule with WCAG 2's luminance L = ((c / 255 + 0.055) / 1.055) ^ 2.4 for each channel of a gray above 10, and contrast (L1 + 0.05) / (L2 + 0.05). The
// working of the first: black on white, the pixel black, the background at s is 255 (100 - s) / 100. A contrast of 3 with black needs L >= 0.1, but the
// distance that a dark text keeps is 0.1 (3 - 1), so L >= 0.2: c / 255 >= 1.055 * 0.2 ^ (1 / 2.4) - 0.055 = 0.48453, c >= 123.56: s = 51.55. The others
// the same way.
TEST_GROUP (UnderlayLimitsSmallest)
{
  static const LimitCase cases [] =
  {
    { "black on white, 3.0",                                      RGB (0, 0, 0),       RGB (255, 255, 255), 3.0, 51 },
    // the pixel white: 255 s / 100; a contrast of 3 with white needs L <= 0.3, c <= 148.87
    { "white on black, 3.0",                                      RGB (255, 255, 255), RGB (0, 0, 0),       3.0, 58 },
    // L >= 0.35: c >= 159.7
    { "black on white, 4.5",                                      RGB (0, 0, 0),       RGB (255, 255, 255), 4.5, 37 },
    { "dark gray on near-white, 3.0 (L >= 0.213, c >= 127.2)",    RGB (30, 30, 30),    RGB (250, 250, 250), 3.0, 49 },
    // a text that is darker than its background, but light enough for the contrast to be the larger demand: L >= 3 * 0.2059 - 0.05 = 0.5678
    { "gray on white, 3.0 (c >= 198.5)",                          RGB (110, 110, 110), RGB (255, 255, 255), 3.0, 22 },
    { "light gray on dark gray, 3.0 (c <= 125.0)",                RGB (220, 220, 220), RGB (30, 30, 30),    3.0, 42 },
    // a text lighter than its background: the pixel white, 100 + 155 s / 100 <= 111.1
    { "200 on 100, 3.0",                                          RGB (200, 200, 200), RGB (100, 100, 100), 3.0, 7 },
    // blue on yellow: blue is darker, the pixel black: yellow's red and green 255 (100 - s) / 100 >= 157.9, blue 0
    { "blue on yellow, 3.0",                                      RGB (0, 0, 255),     RGB (255, 255, 0),   3.0, 38 },
    // The contrast falls and then rises again: 200 on black, the background going to white, passes 200 at s = 78 (a contrast of 1) and ends at 255
    // with 1.67, which is above 1.5; but on the way it falls below that at 163.4
    { "200 on black, 1.5: every strength on the way counts",      RGB (200, 200, 200), RGB (0, 0, 0),       1.5, 64 },
    { "a text that cannot be told from its background: none",     RGB (128, 128, 128), RGB (128, 128, 128), 3.0, 100 },
    { "a contrast of 1: none",                                    RGB (0, 0, 0),       RGB (255, 255, 255), 1.0, 100 },
    { "a contrast below 1: none",                                 RGB (255, 255, 255), RGB (0, 0, 0),       0.5, 100 },
  } ;
  for (const LimitCase &c : cases)
  {
    const std::vector<COLORREF> worst (1, LightOf (c.Text) > LightOf (c.Back) ? RGB (255, 255, 255) : RGB (0, 0, 0)) ;
    const int alpha = Kept (worst, 255, c.Text, c.Back, c.MinContrast) [0] ;
    CHECK_CONTEXT ("%s: an alpha of %d", c.Name, alpha) ;
    // (rounded down, and a little less for white, since the table ends beyond it, at 256)
    if (c.Limit == 100)
      CHECK_EQ (alpha, 255) ;
    else
      CHECK (alpha >= UnderlayAlpha (c.Limit) - 2 && alpha <= UnderlayAlpha (c.Limit + 1)) ;
  }
}

struct LimitPair
{
  const char  *Name ;
  COLORREF    Text ;
  COLORREF    Back ;
  double      Off ;                   // how far below the contrast that is asked for the table may come: a part of it
} ;

const LimitPair LimitPairs [] =
{
  { "white on black",           RGB (255, 255, 255), RGB (0, 0, 0),       0.015 },
  { "black on white",           RGB (0, 0, 0),       RGB (255, 255, 255), 0.015 },
  { "light gray on dark gray",  RGB (220, 220, 220), RGB (30, 30, 30),    0.015 },
  { "yellow on blue",           RGB (255, 255, 0),   RGB (0, 0, 128),     0.015 },
  { "blue on yellow",           RGB (0, 0, 255),     RGB (255, 255, 0),   0.015 },
  { "dark blue on cream",       RGB (7, 54, 66),     RGB (253, 246, 227), 0.015 },
  // a contrast of 4.1 from the start: with 4.5 or more to keep, a pixel may not take anything from it
  { "gray on light gray",       RGB (110, 110, 110), RGB (230, 230, 230), 0.05 },
  // and here the background has not even the light that a contrast of 3 asks for with a black text
  { "black on gray",            RGB (0, 0, 0),       RGB (120, 120, 120), 0.05 },
} ;

// What a text has left on a background of this light, as a part of what it is to keep: 1 is just enough. That is its contrast, and for one that is darker
// than its own background also the distance to that, 0.1 for every 1 of contrast above 1; of both no more than it has on its own background.
double LeftOf (double text, double back, double contrast, double light)
{
  const double own = RatioOf (text, back) ;
  const double wanted = own < contrast ? own : contrast ;
  const double left = RatioOf (text, light) / wanted ;

  if (text > back)
    return (left) ;
  const double most = back - text ;
  const double apart = 0.1 * (wanted - 1.0) < most ? 0.1 * (wanted - 1.0) : most ;
  return ((light - text) / apart < left ? (light - text) / apart : left) ;
}

// whether it has anything to spare there
bool Spares (const LimitPair &pair, double contrast)
{
  return (LeftOf (LightOf (pair.Text), LightOf (pair.Back), contrast, LightOf (pair.Back)) > 1.001) ;
}

// Whatever the picture is, the text keeps what it is to keep; no pixel is stronger than it was set; and one that leaves the text that even at twice
// the strength is as it was. (The last not for a text that has nothing to spare on its own background: there every color does harm or does none at all,
// and one that is next to a harmful one in the table of limits is made weaker with it.)
TEST_GROUP (UnderlayLimitsKept)
{
  const std::vector<COLORREF> colors = AllColors () ;

  for (const LimitPair &pair : LimitPairs)
    for (double contrast : { 3.0, 4.5, 7.0 })
    {
      const double text = LightOf (pair.Text) ;
      const double back = LightOf (pair.Back) ;
      for (int alpha : { 77, 127, 191, 255 })
      {
        const std::vector<int> kept = Kept (colors, alpha, pair.Text, pair.Back, contrast) ;
        const UnderlayImage image = RowOf (colors, alpha) ;
        double  least = 100.0 ;
        int     stronger = 0 ;
        int     harmless = 0 ;
        int     changed = 0 ;
        for (size_t i = 0 ; i < colors.size () ; i++)
        {
          const unsigned char *pixel = &image.Pixels [i * 4] ;
          const double left = LeftOf (text, back, contrast, LightShown (pixel, pair.Back, kept [i])) ;
          least = left < least ? left : least ;
          stronger += kept [i] > alpha ;
          if (alpha != 127 || !Spares (pair, contrast))
            continue ;
          bool free = true ;
          for (int further = 134 ; further <= 254 ; further += 10)
            free = free && LeftOf (text, back, contrast, LightShown (pixel, pair.Back, further)) >= 1.0 ;
          harmless += free ;
          changed += free && kept [i] != alpha ;
        }
        CHECK_CONTEXT ("%s, %.1f, an alpha of %d: %.3f is left of what the text is to keep", pair.Name, contrast, alpha, least) ;
        CHECK (least >= 1.0 - pair.Off) ;
        CHECK_CONTEXT ("%s, %.1f, an alpha of %d: no pixel stronger than before", pair.Name, contrast, alpha) ;
        CHECK_EQ (stronger, 0) ;
        if (alpha != 127 || !Spares (pair, contrast))
          continue ;
        CHECK_CONTEXT ("%s, %.1f, an alpha of %d: of %d harmless pixels, those that are changed", pair.Name, contrast, alpha, harmless) ;
        CHECK_EQ (changed, 0) ;
        CHECK (harmless > 100) ;
      }
    }
}

// what is bright stays brighter than what is less so: a sky keeps its clouds. And more strength makes no pixel weaker.
TEST_GROUP (UnderlayLimitsOrder)
{
  std::vector<COLORREF> grays ;
  for (int v = 0 ; v < 256 ; v++)
    grays.push_back (RGB (v, v, v)) ;

  for (bool dark : { true, false })
  {
    const COLORREF text = dark ? RGB (255, 255, 255) : RGB (0, 0, 0) ;
    const COLORREF back = dark ? RGB (0, 0, 0) : RGB (255, 255, 255) ;
    for (int alpha : { 166, 191, 217, 255 })
    {
      const std::vector<int> kept = Kept (grays, alpha, text, back, 3.0) ;
      std::vector<int> shown ;
      int backwards = 0 ;
      for (int v = 0 ; v < 256 ; v++)
      {
        shown.push_back (Shown (v, GetRValue (back), kept [v])) ;
        backwards += v > 0 && shown [v] < shown [v - 1] - 1 ;
      }
      CHECK_CONTEXT ("%s background, an alpha of %d: no gray darker than the one before it", dark ? "a black" : "a white", alpha) ;
      CHECK_EQ (backwards, 0) ;
      // the quarter of the grays next to the one with the smallest limit, which one cut for all would make one gray
      const int range = dark ? shown [255] - shown [191] : shown [64] - shown [0] ;
      CHECK_CONTEXT ("%s background, an alpha of %d: %d between the last quarter of the grays", dark ? "a black" : "a white", alpha, range) ;
      CHECK (range >= (dark ? 10 : 7)) ;
    }
  }

  const std::vector<COLORREF> colors = AllColors () ;
  for (const LimitPair &pair : LimitPairs)
  {
    std::vector<int> before (colors.size (), 0) ;
    int weaker = 0 ;
    for (int strength = 20 ; strength <= 100 ; strength += 10)
    {
      const std::vector<int> kept = Kept (colors, UnderlayAlpha (strength), pair.Text, pair.Back, 3.0) ;
      for (size_t i = 0 ; i < colors.size () ; i++)
        weaker += kept [i] < before [i] - 1 ;
      before = kept ;
    }
    CHECK_CONTEXT ("%s: with more strength no pixel is weaker", pair.Name) ;
    CHECK_EQ (weaker, 0) ;
  }
}

// The space right of the text: alphas above AtText. White has the smallest limit behind a white text on black.
TEST_GROUP (UnderlayLimitsBeside)
{
  static const int alphas [] = { 20, 100, 153, 180, 204, 230, 255 } ;
  const int n = sizeof (alphas) / sizeof (alphas [0]) ;
  UnderlayLimits limits ;
  UnderlayFindLimits (&limits, RGB (255, 255, 255), RGB (0, 0, 0), 3.0) ;

  for (bool bright : { true, false })
  {
    const std::vector<COLORREF> colors (n, bright ? RGB (255, 255, 255) : RGB (60, 20, 90)) ;
    UnderlayImage beside = RowOf (colors, 0) ;
    UnderlayImage text = beside ;
    for (int i = 0 ; i < n ; i++)
      beside.Pixels [i * 4 + 3] = text.Pixels [i * 4 + 3] = (unsigned char) alphas [i] ;
    UnderlayKeepLimits (&beside, limits, 153) ;
    UnderlayKeepLimits (&text, limits, 255) ;
    for (int i = 0 ; i < n ; i++)
    {
      const int got = beside.Pixels [i * 4 + 3] ;
      const int there = text.Pixels [i * 4 + 3] ;
      CHECK_CONTEXT ("%s, an alpha of %d becomes %d (%d were text there)", bright ? "white" : "a dark color", alphas [i], got, there) ;
      if (!bright)
        CHECK (got == alphas [i] && there == alphas [i]) ;
      else if (alphas [i] <= 153)
        CHECK_EQ (got, there) ;
      else
        CHECK (got > there && got > beside.Pixels [i * 4 - 1] && got <= alphas [i]) ;
      // (the limit of white is 148)
      CHECK (!bright || there <= 149) ;
    }
    CHECK_CONTEXT ("%s, at the far end: all of its strength", bright ? "white" : "a dark color") ;
    CHECK_EQ ((int) beside.Pixels [(n - 1) * 4 + 3], 255) ;
  }
}

// what is counted; what is left alone; and when the limits are worked out again
TEST_GROUP (UnderlayLimitsFound)
{
  const std::vector<COLORREF> colors = { RGB (255, 255, 255), RGB (40, 40, 40), RGB (250, 250, 240), RGB (0, 0, 0), RGB (200, 0, 0) } ;
  size_t weaker = 0 ;

  Kept (colors, 255, RGB (255, 255, 255), RGB (0, 0, 0), 3.0, &weaker) ;
  CHECK_CONTEXT ("white on black, at 100: the two bright ones of five") ;
  CHECK_EQ ((int) weaker, 2) ;
  Kept (colors, 255, RGB (0, 0, 0), RGB (255, 255, 255), 3.0, &weaker) ;
  CHECK_CONTEXT ("black on white, at 100: the two dark ones of five, and the red") ;
  CHECK_EQ ((int) weaker, 3) ;
  const std::vector<int> half = Kept (colors, 128, RGB (255, 255, 255), RGB (0, 0, 0), 3.0, &weaker) ;
  CHECK_CONTEXT ("at 50 even white is below its limit: nothing is changed") ;
  CHECK (weaker == 0 && half == std::vector<int> (colors.size (), 128)) ;

  // nothing but the alphas
  UnderlayImage image = RowOf (colors, 255) ;
  const UnderlayImage before = image ;
  UnderlayLimits limits ;
  CHECK_CONTEXT ("limits that were never worked out: nothing is done") ;
  CHECK (UnderlayKeepLimits (&image, limits, 255) == 0 && image.Pixels == before.Pixels) ;
  UnderlayFindLimits (&limits, RGB (255, 255, 255), RGB (0, 0, 0), 3.0) ;
  UnderlayKeepLimits (&image, limits, 255) ;
  bool same = image.Pixels.size () == before.Pixels.size () && image.Pixels != before.Pixels ;
  for (size_t i = 0 ; i < before.Pixels.size () ; i++)
    same = same && (i % 4 == 3 || image.Pixels [i] == before.Pixels [i]) ;
  CHECK_CONTEXT ("red, green and blue are as they were") ;
  CHECK (same) ;
  CHECK_CONTEXT ("no picture: nothing is done") ;
  UnderlayImage none ;
  CHECK (UnderlayKeepLimits (&none, limits, 255) == 0 && UnderlayKeepLimits (NULL, limits, 255) == 0 && none.Pixels.empty ()) ;

  // the same colors and contrast again: what is there is left (marked here by a value that it would not have)
  CHECK_CONTEXT ("limits for a light text") ;
  CHECK (limits.Lighter && !limits.Loads.empty ()) ;
  limits.Loads [0] = 12345 ;
  UnderlayFindLimits (&limits, RGB (255, 255, 255), RGB (0, 0, 0), 3.0) ;
  CHECK_CONTEXT ("the same ones: not worked out again") ;
  CHECK_EQ ((int) limits.Loads [0], 12345) ;
  UnderlayFindLimits (&limits, RGB (255, 255, 255), RGB (0, 0, 0), 4.5) ;
  CHECK_CONTEXT ("another contrast: worked out again") ;
  CHECK (limits.Loads [0] != 12345) ;
  limits.Loads [0] = 12345 ;
  UnderlayFindLimits (&limits, RGB (255, 255, 255), RGB (0, 0, 64), 4.5) ;
  CHECK_CONTEXT ("another background: worked out again") ;
  CHECK (limits.Loads [0] != 12345) ;
  limits.Loads [0] = 12345 ;
  UnderlayFindLimits (&limits, RGB (255, 255, 200), RGB (0, 0, 64), 4.5) ;
  CHECK_CONTEXT ("another text: worked out again") ;
  CHECK (limits.Loads [0] != 12345) ;
  UnderlayFindLimits (&limits, RGB (0, 0, 0), RGB (255, 255, 255), 3.0) ;
  CHECK_CONTEXT ("limits for a dark text") ;
  CHECK (!limits.Lighter && !limits.Loads.empty ()) ;
  UnderlayFindLimits (&limits, RGB (0, 0, 0), RGB (255, 255, 255), 1.0) ;
  CHECK_CONTEXT ("no contrast asked for: no limits") ;
  CHECK (limits.Loads.empty ()) ;
}

//------------------------------------------------------------------------------------------------------------------------
// The settings

bool SameSettings (const UnderlaySettings &a, const UnderlaySettings &b)
{
  return (a.Panes == b.Panes && a.Strength == b.Strength && a.Size == b.Size && a.Position == b.Position && a.Line == b.Line &&
          a.MinContrast == b.MinContrast && a.HideRenderWindow == b.HideRenderWindow && a.LineFade == b.LineFade) ;
}

// settings as text for a failure's message, in the order of the members
std::string Show (const UnderlaySettings &s)
{
  char buffer [120] ;
  snprintf (buffer, sizeof (buffer), "%d %d %d %d %d %d %d %d", s.Panes, s.Strength, s.Size, s.Position, s.Line, s.MinContrast,
            s.HideRenderWindow, s.LineFade) ;
  return (buffer) ;
}

TEST_GROUP (UnderlaySettings)
{
  UnderlaySettings d = UnderlayDefaults () ;
  CHECK_CONTEXT ("the defaults: both panes, 75, fit, at the right, 75, 3.0, the render window not kept hidden, a fade of 2 rows (got %s)",
                 Show (d).c_str ()) ;
  CHECK (d.Panes == upBoth && d.Strength == 75 && d.Size == (int) UnderlaySize::Fit && d.Position == upoRight && d.Line == 75 &&
         d.MinContrast == 30 && d.HideRenderWindow == 0 && d.LineFade == 2) ;

  UnderlaySettings in = { upBoth, 100, 2, 8, 0, 210, 0, 10 } ;
  CHECK_CONTEXT ("the ends of every range kept (size 2: actual; position 8: the bottom right; a fade of 10)") ;
  CHECK (SameSettings (UnderlayChecked (in), in)) ;
  UnderlaySettings low = { upOff, 0, 0, 0, 100, 10, 1, 0 } ;
  CHECK_CONTEXT ("the other ends kept (size 0: fit; position 0: the top left; a fade of 0: a hard edge)") ;
  CHECK (SameSettings (UnderlayChecked (low), low)) ;

  UnderlaySettings out = { 4, 101, 3, 9, -1, 9, 2, 11 } ;
  CHECK_CONTEXT ("every value just outside its range: the defaults") ;
  CHECK (SameSettings (UnderlayChecked (out), d)) ;
  UnderlaySettings neg = { -1, -1, -1, -1, 101, 211, -1, -1 } ;
  CHECK_CONTEXT ("the other sides: the defaults") ;
  CHECK (SameSettings (UnderlayChecked (neg), d)) ;
  UnderlaySettings one = d ;
  one.Strength = 40 ;
  one.Size = 7 ;
  one.Position = upoTopRight ;
  UnderlaySettings want = d ;
  want.Strength = 40 ;
  want.Position = upoTopRight ;
  CHECK_CONTEXT ("only the value outside its range replaced: a size that is none leaves the position") ;
  CHECK (SameSettings (UnderlayChecked (one), want)) ;

  // whether two are the same, asked of the program: each of the values counts
  CHECK_CONTEXT ("the same settings") ;
  CHECK (UnderlaySameSettings (d, d) && UnderlaySameSettings (in, in)) ;
  for (int i = 0 ; i < 8 ; i++)
  {
    UnderlaySettings other = d ;
    int *values [8] = { &other.Panes, &other.Strength, &other.Size, &other.Position, &other.Line, &other.MinContrast,
                        &other.HideRenderWindow, &other.LineFade } ;
    *values [i] += 1 ;
    CHECK_CONTEXT ("other settings: %s and %s", Show (d).c_str (), Show (other).c_str ()) ;
    CHECK (!UnderlaySameSettings (d, other)) ;
  }
}

// a settings file's keys and values as text ("Key=1 Key=2"), in the order of the names
std::string Show (const UnderlayKeys &keys)
{
  std::string s ;
  for (UnderlayKeys::const_iterator i = keys.begin () ; i != keys.end () ; ++i)
    s += (s.empty () ? "" : " ") + i->first + "=" + std::to_string (i->second) ;
  return (s) ;
}

struct KeysCase
{
  const char    *Name ;
  UnderlayKeys  Keys ;                // what the file holds
  int           Size ;                // what is to come of it
  int           Position ;
} ;

TEST_GROUP (UnderlayFromKeys)
{
  const KeysCase cases [] =
  {
    { "an empty file: fit at the right",                          {},                                              0, 5 },
    { "a size and a position",                                    { { "UnderlaySize", 1 }, { "UnderlayPosition", 8 } }, 1, 8 },
    { "a size alone: at the right",                               { { "UnderlaySize", 2 } },                       2, 5 },
    { "a position alone: fit",                                    { { "UnderlayPosition", 0 } },                   0, 0 },
    // each value outside its range by itself
    { "a size that is none, a position that is one",              { { "UnderlaySize", 3 }, { "UnderlayPosition", 7 } }, 0, 7 },
    { "a size that is one, a position that is none",              { { "UnderlaySize", 2 }, { "UnderlayPosition", 9 } }, 2, 5 },
    { "values below their ranges",                                { { "UnderlaySize", -1 }, { "UnderlayPosition", -1 } }, 0, 5 },
    // The placement of a file that has neither a size nor a position. It says where the picture is, whatever the defaults are.
    { "placement 0: fit in the middle",                           { { "UnderlayPlacement", 0 } },                  0, 4 },
    { "placement 1: fill in the middle",                          { { "UnderlayPlacement", 1 } },                  1, 4 },
    { "placement 2: actual in the middle",                        { { "UnderlayPlacement", 2 } },                  2, 4 },
    { "placement 3: fit at the right",                            { { "UnderlayPlacement", 3 } },                  0, 5 },
    { "a placement that is none",                                 { { "UnderlayPlacement", 4 } },                  0, 5 },
    { "a placement below them",                                   { { "UnderlayPlacement", -1 } },                 0, 5 },
    // with either of the two keys in the file the placement says nothing any more
    { "a placement beside a size",                                { { "UnderlayPlacement", 0 }, { "UnderlaySize", 2 } }, 2, 5 },
    { "a placement beside a position",                            { { "UnderlayPlacement", 1 }, { "UnderlayPosition", 6 } }, 0, 6 },
    { "a placement beside both",                                  { { "UnderlayPlacement", 3 }, { "UnderlaySize", 1 }, { "UnderlayPosition", 4 } }, 1, 4 },
    { "a placement beside a size that is none",                   { { "UnderlayPlacement", 0 }, { "UnderlaySize", 9 } }, 0, 5 },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    UnderlaySettings s = UnderlayFromKeys (cases [i].Keys) ;
    CHECK_CONTEXT ("%s: size %d and position %d, expected %d and %d", cases [i].Name, s.Size, s.Position, cases [i].Size, cases [i].Position) ;
    CHECK (s.Size == cases [i].Size && s.Position == cases [i].Position) ;
    // (these keys say nothing about the others)
    UnderlaySettings want = UnderlayDefaults () ;
    want.Size = cases [i].Size ;
    want.Position = cases [i].Position ;
    CHECK_CONTEXT ("%s: all else as the defaults (got %s)", cases [i].Name, Show (s).c_str ()) ;
    CHECK (SameSettings (s, want)) ;
  }

  // every key, each with a value of its own
  UnderlayKeys all = { { "Underlay", 3 }, { "UnderlayStrength", 40 }, { "UnderlaySize", 1 }, { "UnderlayPosition", 2 }, { "UnderlayLine", 60 },
                       { "UnderlayMinContrast", 45 }, { "UnderlayHideRenderWindow", 1 }, { "UnderlayLineFade", 5 } } ;
  UnderlaySettings want = { upBoth, 40, 1, 2, 60, 45, 1, 5 } ;
  CHECK_CONTEXT ("every key read into its own setting (got %s)", Show (UnderlayFromKeys (all)).c_str ()) ;
  CHECK (SameSettings (UnderlayFromKeys (all), want)) ;
  all ["UnderlayStrength"] = 101 ;
  all ["UnderlayLineFade"] = 11 ;
  want.Strength = 75 ;
  want.LineFade = 2 ;
  CHECK_CONTEXT ("values outside their ranges: their defaults, the others kept (got %s)", Show (UnderlayFromKeys (all)).c_str ()) ;
  CHECK (SameSettings (UnderlayFromKeys (all), want)) ;

  // every name asked for in the file is one that is read, and the other way round
  std::string names ;
  for (const char * const *name = UnderlayKeyNames ; *name != NULL ; name++)
    names += std::string (names.empty () ? "" : " ") + *name ;
  CHECK_CONTEXT ("the names asked for in the file") ;
  CHECK_EQ (names, std::string ("Underlay UnderlayStrength UnderlaySize UnderlayPosition UnderlayLine UnderlayMinContrast "
                                "UnderlayHideRenderWindow UnderlayLineFade UnderlayPlacement")) ;
}

TEST_GROUP (UnderlayChangedKeys)
{
  UnderlaySettings old = UnderlayDefaults () ;
  UnderlaySettings s = old ;
  CHECK_CONTEXT ("nothing changed: nothing written") ;
  CHECK_EQ (Show (UnderlayChangedKeys (old, s)), std::string ("")) ;
  s.Strength = 40 ;
  CHECK_CONTEXT ("the strength alone") ;
  CHECK_EQ (Show (UnderlayChangedKeys (old, s)), std::string ("UnderlayStrength=40")) ;
  s.Panes = upEditor ;
  s.Line = 0 ;
  s.MinContrast = 10 ;
  s.HideRenderWindow = 1 ;
  s.LineFade = 0 ;
  CHECK_CONTEXT ("each setting under its key") ;
  CHECK_EQ (Show (UnderlayChangedKeys (old, s)), std::string ("Underlay=1 UnderlayHideRenderWindow=1 UnderlayLine=0 UnderlayLineFade=0 "
                                                              "UnderlayMinContrast=10 UnderlayStrength=40")) ;
  // the size and the position are written together: as soon as one of them is in the file, the placement that a file may
  // still hold from an earlier version says nothing any more
  s = old ;
  s.Size = (int) UnderlaySize::Actual ;
  CHECK_CONTEXT ("another size: the position with it") ;
  CHECK_EQ (Show (UnderlayChangedKeys (old, s)), std::string ("UnderlayPosition=5 UnderlaySize=2")) ;
  s = old ;
  s.Position = upoBottomLeft ;
  CHECK_CONTEXT ("another position: the size with it") ;
  CHECK_EQ (Show (UnderlayChangedKeys (old, s)), std::string ("UnderlayPosition=6 UnderlaySize=0")) ;

  // a file with a placement of 3 (fit at the right): read, one setting changed, written into it, read again. What was
  // not changed is as it was, and the placement stays in the file as it is.
  for (int change = 0 ; change < 3 ; change++)
  {
    UnderlayKeys file = { { "UnderlayPlacement", 3 }, { "UnderlayStrength", 30 } } ;
    UnderlaySettings first = UnderlayFromKeys (file) ;
    UnderlaySettings then = first ;
    if (change == 0)
      then.Size = (int) UnderlaySize::Actual ;
    else if (change == 1)
      then.Position = upoBottomRight ;
    else
      then.Strength = 55 ;
    UnderlayKeys written = UnderlayChangedKeys (first, then) ;
    for (UnderlayKeys::const_iterator i = written.begin () ; i != written.end () ; ++i)
      file [i->first] = i->second ;
    UnderlaySettings again = UnderlayFromKeys (file) ;
    CHECK_CONTEXT ("fit at the right carried over, one setting changed (%d), read again: %s, expected %s (the file: %s)", change,
                   Show (again).c_str (), Show (then).c_str (), Show (file).c_str ()) ;
    CHECK (SameSettings (again, then)) ;
    CHECK_CONTEXT ("the placement in the file as it was (the file: %s)", Show (file).c_str ()) ;
    CHECK (file ["UnderlayPlacement"] == 3 && written.count ("UnderlayPlacement") == 0) ;
  }
}

//------------------------------------------------------------------------------------------------------------------------
// The small window with the settings: what of it needs no window

TEST_GROUP (UnderlaySightText)
{
  struct SightCase
  {
    const char    *Name ;
    UnderlaySight Sight ;               // high contrast, a pane chosen, a picture, a file outside it, dimmed, lightened
    const char    *Text ;
  } ;
  static const char highContrast [] = "Not shown while Windows high contrast is on." ;
  static const char noPicture [] = "No picture yet. Render a scene, and its picture appears here." ;
  static const char outside [] = "The file in view is not part of the last render, so it shows no picture." ;
  static const SightCase cases [] =
  {
    { "the picture is seen as it is set",             { false, true, true, false, false, false },   "" },
    { "off",                                          { false, false, true, false, false, false },  "" },
    { "off: nothing else matters",                    { false, false, false, true, true, true },    "" },
    { "high contrast",                                { true, true, true, false, false, false },    highContrast },
    { "high contrast comes first",                    { true, true, false, true, true, true },      highContrast },
    { "high contrast, also while it is off",          { true, false, false, false, false, false },  highContrast },
    { "no picture",                                   { false, true, false, false, false, false },  noPicture },
    { "no picture comes before the file",             { false, true, false, true, true, false },    noPicture },
    { "a file outside the render",                    { false, true, true, true, false, false },    outside },
    { "a file outside the render, before the limits", { false, true, true, true, true, true },      outside },
    { "bright parts behind a light text",             { false, true, true, false, true, false },
      "Bright parts of the picture are dimmed, to protect the text's contrast." },
    { "dark parts behind a dark text",                { false, true, true, false, false, true },
      "Dark parts of the picture are lightened, to protect the text's contrast." },
    { "one in the editor, the other in the messages", { false, true, true, false, true, true },
      "Bright and dark parts of the picture are weaker, to protect the text's contrast." },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    CHECK_CONTEXT ("%s", cases [i].Name) ;
    CHECK_EQ (UnderlaySightText (cases [i].Sight), std::string (cases [i].Text)) ;
  }
}

TEST_GROUP (UnderlayKeyOfProgram)
{
  struct KeyCase
  {
    const char  *Name ;
    UINT        Key ;
    bool        Ctrl ;
    bool        Program ;
  } ;
  static const KeyCase cases [] =
  {
    { "F1",                     VK_F1,        false,  true },
    { "F5",                     VK_F5,        false,  true },
    { "F9, Peek's key",         VK_F9,        false,  true },
    { "F24",                    VK_F24,       false,  true },
    { "the key before F1",      VK_F1 - 1,    false,  false },
    { "the key after F24",      VK_F24 + 1,   false,  false },
    { "Ctrl+F5",                VK_F5,        true,   true },
    { "Ctrl+N",                 'N',          true,   true },
    { "Ctrl+Tab",               VK_TAB,       true,   true },
    { "Ctrl+Right",             VK_RIGHT,     true,   true },
    { "a letter, also with Alt", 'S',         false,  false },
    { "Tab",                    VK_TAB,       false,  false },
    { "an arrow key",           VK_LEFT,      false,  false },
    { "Enter",                  VK_RETURN,    false,  false },
    { "Space",                  VK_SPACE,     false,  false },
    { "Esc",                    VK_ESCAPE,    false,  false },
    { "Alt by itself",          VK_MENU,      false,  false },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    CHECK_CONTEXT ("%s", cases [i].Name) ;
    CHECK_EQ (UnderlayKeyOfProgram (cases [i].Key, cases [i].Ctrl), cases [i].Program) ;
  }
}

TEST_GROUP (UnderlayRenderWindowStep)
{
  // what a change of the settings does to the render window
  struct StepCase
  {
    const char  *Name ;
    int         OldPanes, OldHide ;
    int         NewPanes, NewHide ;
    bool        OnShow ;                            // the picture is on show behind the text after the change
    bool        Visible ;                           // the render's window is on the screen
    bool        KeptBack ;                          // it was kept hidden
    int         Step ;
  } ;
  static const StepCase cases [] =
  {
    // a window that was kept hidden
    { "Show behind off",                        upEditor, 1,    upOff, 1,       false,  false,  true,   uwsShow },
    { "no longer to be kept hidden",            upEditor, 1,    upEditor, 0,    true,   false,  true,   uwsShow },
    { "behind another pane, on show there",     upEditor, 1,    upMessages, 1,  true,   false,  true,   uwsNone },
    { "behind another pane, not on show",       upEditor, 1,    upMessages, 1,  false,  false,  true,   uwsShow },
    { "behind both panes",                      upEditor, 1,    upBoth, 1,      true,   false,  true,   uwsNone },
    // ... and is on the screen all the same, for a real-time render: it goes when another render starts
    { "real-time: behind another pane",         upEditor, 1,    upMessages, 1,  false,  true,   true,   uwsNone },
    { "real-time: the same, on show there",     upEditor, 1,    upMessages, 1,  true,   true,   true,   uwsNone },
    { "real-time: Show behind off",             upEditor, 1,    upOff, 1,       false,  true,   true,   uwsShow },
    { "real-time: no longer to be kept hidden", upEditor, 1,    upEditor, 0,    false,  true,   true,   uwsShow },
    // another strength, or size: the slider on its way to 0, or a file in view that is not part of the render
    { "the picture gone with its strength",     upBoth, 1,      upBoth, 1,      false,  false,  true,   uwsNone },
    { "the picture as before",                  upBoth, 1,      upBoth, 1,      true,   false,  true,   uwsNone },
    // a window that is open
    { "to be kept hidden from now on",          upEditor, 0,    upEditor, 1,    true,   true,   false,  uwsHide },
    { "to be kept hidden, not on show",         upEditor, 0,    upEditor, 1,    false,  true,   false,  uwsNone },
    { "to be kept hidden, but nothing chosen",  upOff, 0,       upOff, 1,       false,  true,   false,  uwsNone },
    { "Show behind chosen, hidden with it",     upOff, 1,       upEditor, 1,    true,   true,   false,  uwsHide },
    { "Show behind chosen, not hidden",         upOff, 0,       upEditor, 0,    true,   true,   false,  uwsNone },
    // the user had it shown while it was to be kept hidden: it stays until that is chosen anew
    { "both panes, shown by the user",          upEditor, 1,    upBoth, 1,      true,   true,   false,  uwsNone },
    { "another strength, shown by the user",    upEditor, 1,    upEditor, 1,    true,   true,   false,  uwsNone },
    // none is open, and none was kept hidden: the user closed it, or there is none
    { "to be kept hidden, none open",           upEditor, 0,    upEditor, 1,    true,   false,  false,  uwsNone },
    { "Show behind off, none open",             upEditor, 1,    upOff, 1,       false,  false,  false,  uwsNone },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    const StepCase &c = cases [i] ;
    UnderlaySettings before = UnderlayDefaults () ;
    before.Panes = c.OldPanes ;
    before.HideRenderWindow = c.OldHide ;
    UnderlaySettings after = before ;
    after.Panes = c.NewPanes ;
    after.HideRenderWindow = c.NewHide ;
    CHECK_CONTEXT ("%s", c.Name) ;
    CHECK_EQ ((int) UnderlayRenderWindowStep (before, after, c.OnShow, c.Visible, c.KeptBack), c.Step) ;
    // the other settings have no say
    after.Strength = 0 ;
    after.Size = 1 ;
    after.Position = 0 ;
    CHECK_CONTEXT ("%s, other settings changed too", c.Name) ;
    CHECK_EQ ((int) UnderlayRenderWindowStep (before, after, c.OnShow, c.Visible, c.KeptBack), c.Step) ;
  }
}

TEST_GROUP (UnderlayPause)
{
  struct PauseCase
  {
    const char  *Name ;
    unsigned    Took ;
    unsigned    Pause ;
  } ;
  static const PauseCase cases [] =
  {
    { "nothing to copy",                                  0,            200 },
    { "a small picture: five times a second at most",     20,           200 },
    { "ten times as long as the last copy took",          21,           210 },
    { "a tenth of a second is hardly noticed",            100,          1000 },
    { "more than that is, so it comes less often",        101,          3030 },
    { "8000 x 8000 pixels",                               240,          7200 },
    { "never longer than a minute",                       2001,         60000 },
    { "nor when the machine was busy with other things",  4000000000u,  60000 },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    CHECK_CONTEXT ("%s: after %u ms", cases [i].Name, cases [i].Took) ;
    CHECK_EQ (UnderlayPause (cases [i].Took), cases [i].Pause) ;
  }
}

TEST_GROUP (UnderlayPositionMoved)
{
  // where each arrow key leads from each of the nine: one on, and nowhere at the edge
  struct ArrowCase
  {
    const char  *Name ;
    UINT        Key ;
    int         To [UnderlayPositionCount] ;
  } ;
  static const ArrowCase cases [] =
  {
    { "left",   VK_LEFT,  { 0, 0, 1,  3, 3, 4,  6, 6, 7 } },
    { "right",  VK_RIGHT, { 1, 2, 2,  4, 5, 5,  7, 8, 8 } },
    { "up",     VK_UP,    { 0, 1, 2,  0, 1, 2,  3, 4, 5 } },
    { "down",   VK_DOWN,  { 3, 4, 5,  6, 7, 8,  6, 7, 8 } },
    { "Tab",    VK_TAB,   { 0, 1, 2,  3, 4, 5,  6, 7, 8 } },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
    for (int from = 0 ; from < UnderlayPositionCount ; from++)
    {
      CHECK_CONTEXT ("%s from position %d", cases [i].Name, from) ;
      CHECK_EQ (UnderlayPositionMoved (from, cases [i].Key), cases [i].To [from]) ;
    }
}

bool Same (const RECT &a, const RECT &b)
{
  return (a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom) ;
}

std::string Show (const RECT &r)
{
  char buffer [80] ;
  snprintf (buffer, sizeof (buffer), "(%ld, %ld, %ld, %ld)", r.left, r.top, r.right, r.bottom) ;
  return (buffer) ;
}

TEST_GROUP (UnderlayPositionName)
{
  std::set<std::string> names ;

  for (int i = 0 ; i < UnderlayPositionCount ; i++)
    names.insert (UnderlayPositionName (i)) ;
  CHECK_EQ ((int) names.size (), UnderlayPositionCount) ;
  CHECK (std::string (UnderlayPositionName (upoTopLeft)) == "Top left") ;
  CHECK (std::string (UnderlayPositionName (upoMiddle)) == "Middle") ;
  CHECK (std::string (UnderlayPositionName (upoBottomRight)) == "Bottom right") ;
  CHECK (std::string (UnderlayPositionName (-1)).empty ()) ;
  CHECK (std::string (UnderlayPositionName (UnderlayPositionCount)).empty ()) ;
}

TEST_GROUP (UnderlayPositionMark)
{
  // a mark 4 wide in the middle 12x13 pixels of a button: 8 left over across and 9 down, so that it stands 0, 4 or 8 from
  // the left and 0, 4 (9 / 2 rounded down) or 9 from the top
  const RECT inside = { 5, 6, 17, 19 } ;
  for (int position = 0 ; position < UnderlayPositionCount ; position++)
  {
    static const int left [3] = { 5, 9, 13 } ;
    static const int top [3] = { 6, 10, 15 } ;
    RECT want = { left [position % 3], top [position / 3], left [position % 3] + 4, top [position / 3] + 4 } ;
    RECT mark = UnderlayPositionMark (position, inside, 4) ;
    CHECK_CONTEXT ("position %d: the mark at %s, expected %s", position, Show (mark).c_str (), Show (want).c_str ()) ;
    CHECK (Same (mark, want)) ;
  }
}

TEST_GROUP (UnderlayWindowFirst)
{
  // a window 300x250 over a text's area from (100, 200) to (1100, 900), 10 from its edges: at its right end (1100 - 10 -
  // 300 = 790), but at its left end for the three positions at the right
  const RECT text = { 100, 200, 1100, 900 } ;
  const RECT right = { 790, 210, 1090, 460 } ;
  const RECT left = { 110, 210, 410, 460 } ;
  for (int position = 0 ; position < UnderlayPositionCount ; position++)
  {
    RECT want = position % 3 == 2 ? left : right ;
    RECT where = UnderlayWindowFirst (text, position, 300, 250, 10) ;
    CHECK_CONTEXT ("position %d: the window at %s, expected %s", position, Show (where).c_str (), Show (want).c_str ()) ;
    CHECK (Same (where, want)) ;
  }
}

TEST_GROUP (UnderlayWindowInside)
{
  struct InsideCase
  {
    const char  *Name ;
    RECT        Work ;
    RECT        Where ;
    RECT        Want ;
  } ;
  static const InsideCase cases [] =
  {
    { "inside",                           { 0, 0, 1920, 1040 },     { 100, 100, 400, 350 },     { 100, 100, 400, 350 } },
    { "touching the right and the bottom", { 0, 0, 1920, 1040 },    { 1620, 790, 1920, 1040 },  { 1620, 790, 1920, 1040 } },
    { "over the right edge",              { 0, 0, 1920, 1040 },     { 1800, 100, 2100, 350 },   { 1620, 100, 1920, 350 } },
    { "over the bottom",                  { 0, 0, 1920, 1040 },     { 100, 1000, 400, 1250 },   { 100, 790, 400, 1040 } },
    { "over the left and the top",        { 0, 0, 1920, 1040 },     { -30, -40, 270, 210 },     { 0, 0, 300, 250 } },
    // a taskbar at the top and one at the left
    { "a work area that begins elsewhere", { 60, 40, 1920, 1080 },  { 10, 10, 310, 260 },       { 60, 40, 360, 290 } },
    { "a monitor left of the first",      { -1920, 0, 0, 1040 },    { -2000, 500, -1700, 750 }, { -1920, 500, -1620, 750 } },
    { "over the edge between two",        { -1920, 0, 0, 1040 },    { -100, 500, 200, 750 },    { -300, 500, 0, 750 } },
    // larger than the work area: its caption stays within reach
    { "larger than the work area",        { 0, 0, 800, 600 },       { 100, 100, 1100, 900 },    { 0, 0, 1000, 800 } },
    { "higher than the work area",        { 0, 0, 800, 600 },       { 100, 100, 400, 900 },     { 100, 0, 400, 800 } },
    // a place written into the settings file by hand, as far out as a number goes: its other edges are past the end
    { "far to the right",                 { 0, 0, 1920, 1040 },     { INT_MAX - 10, 100, INT_MIN + 289, 350 }, { 1620, 100, 1920, 350 } },
    { "far below",                        { 0, 0, 1920, 1040 },     { 100, INT_MAX, 400, INT_MIN + 249 }, { 100, 790, 400, 1040 } },
    { "far to the left",                  { 0, 0, 1920, 1040 },     { INT_MIN, 100, INT_MIN + 300, 350 }, { 0, 100, 300, 350 } },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    RECT where = cases [i].Where ;
    bool moved = UnderlayWindowInside (&where, cases [i].Work) ;
    CHECK_CONTEXT ("%s: at %s, expected %s", cases [i].Name, Show (where).c_str (), Show (cases [i].Want).c_str ()) ;
    CHECK (Same (where, cases [i].Want)) ;
    CHECK_CONTEXT ("%s: whether it was moved", cases [i].Name) ;
    CHECK_EQ (moved, !Same (cases [i].Where, cases [i].Want)) ;
  }
}

// ---- whose picture it is ---------------------------------------------------------------------------------------

// A folder of its own under the system's temporary folder; Remove deletes the named files made in it, then the folder.
class KeyFolder
{
public:
  KeyFolder () : m_Ok (false)
  {
    static int counter ;
    char       base [MAX_PATH] ;
    char       name [MAX_PATH + 128] ;

    DWORD n = GetTempPathA (sizeof (base), base) ;
    if (n == 0 || n >= sizeof (base))
      return ;
    sprintf (name, "%spovwintests-UnderlayKey-%lu-%lu-%d", base, (unsigned long) GetCurrentProcessId (),
             (unsigned long) GetTickCount (), ++counter) ;
    m_Ok = CreateDirectoryA (name, NULL) != 0 ;
    m_Path = name ;
  }

  ~KeyFolder ()
  {
    for (size_t i = 0 ; i < m_Files.size () ; i++)
      DeleteFileA (m_Files [i].c_str ()) ;
    if (m_Ok)
      RemoveDirectoryA (m_Path.c_str ()) ;
  }

  bool Ok (void) const { return (m_Ok) ; }
  const std::string& Path (void) const { return (m_Path) ; }

  bool Make (const char *Name)
  {
    std::string file = m_Path + "\\" + Name ;
    HANDLE h = CreateFileA (file.c_str (), GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL) ;
    if (h == INVALID_HANDLE_VALUE)
      return (false) ;
    CloseHandle (h) ;
    m_Files.push_back (file) ;
    return (true) ;
  }

private:
  bool                      m_Ok ;
  std::string               m_Path ;
  std::vector<std::string>  m_Files ;
} ;

// A to Z lower-cased, every other byte as it is (the rule's _strlwr in the C locale), done here without it
std::string LowerAZ (const std::string &s)
{
  std::string out = s ;
  for (size_t i = 0 ; i < out.size () ; i++)
    if (out [i] >= 'A' && out [i] <= 'Z')
      out [i] = (char) (out [i] - 'A' + 'a') ;
  return (out) ;
}

TEST_GROUP (UnderlayKeyText)
{
  CHECK_CONTEXT ("A to Z lower-cased") ;
  CHECK_EQ (UnderlayKeyText ("C:\\Scenes\\ABC xyz.POV"), std::string ("c:\\scenes\\abc xyz.pov")) ;
  CHECK_CONTEXT ("bytes above 127 kept: the C locale lower-cases A to Z only") ;
  CHECK_EQ (UnderlayKeyText ("C:\\\xC4\xD6\\B.INC"), std::string ("c:\\\xC4\xD6\\b.inc")) ;
  CHECK_CONTEXT ("empty and NULL") ;
  CHECK_EQ (UnderlayKeyText (""), std::string ()) ;
  CHECK_EQ (UnderlayKeyText (NULL), std::string ()) ;
}

TEST_GROUP (UnderlayFileKey)
{
  KeyFolder folder ;
  if (!CHECK (folder.Ok ()))
    return ;
  // the folder's long name, as the rule's second call gives it (the temporary folder may be named in 8.3 form)
  char longFolder [MAX_PATH] ;
  DWORD n = GetLongPathNameA (folder.Path ().c_str (), longFolder, sizeof (longFolder)) ;
  if (!CHECK (n > 0 && n < sizeof (longFolder)))
    return ;
  const char *name = "Underlay Long Scene Name.POV" ;
  if (!CHECK (folder.Make (name)))
    return ;
  std::string want = LowerAZ (std::string (longFolder) + "\\" + name) ;
  std::string full = folder.Path () + "\\" + name ;

  CHECK_CONTEXT ("the full name: its long form, lower-cased") ;
  CHECK_EQ (UnderlayFileKey (full.c_str ()), want) ;
  CHECK_CONTEXT ("the name in other case: the same key") ;
  CHECK_EQ (UnderlayFileKey (LowerAZ (full).c_str ()), want) ;
  std::string upper = full ;
  for (size_t i = 0 ; i < upper.size () ; i++)
    if (upper [i] >= 'a' && upper [i] <= 'z')
      upper [i] = (char) (upper [i] - 'a' + 'A') ;
  CHECK_EQ (UnderlayFileKey (upper.c_str ()), want) ;

  CHECK_CONTEXT ("a relative name, from the current folder") ;
  char saved [MAX_PATH] ;
  DWORD m = GetCurrentDirectoryA (sizeof (saved), saved) ;
  if (CHECK (m > 0 && m < sizeof (saved)) && CHECK (SetCurrentDirectoryA (folder.Path ().c_str ()) != 0))
  {
    std::string relative = UnderlayFileKey (name) ;
    std::string dotted = UnderlayFileKey ((std::string (".\\sub\\..\\") + name).c_str ()) ;
    SetCurrentDirectoryA (saved) ;
    CHECK_EQ (relative, want) ;
    CHECK_CONTEXT ("a relative name through .\\sub\\..\\") ;
    CHECK_EQ (dotted, want) ;
  }

  CHECK_CONTEXT ("the short 8.3 name of the same file") ;
  char shortName [MAX_PATH] ;
  DWORD s = GetShortPathNameA (full.c_str (), shortName, sizeof (shortName)) ;
  if (s > 0 && s < sizeof (shortName) && _stricmp (shortName, full.c_str ()) != 0)
    CHECK_EQ (UnderlayFileKey (shortName), want) ;
  else
  {
    // The temporary folder's volume makes no 8.3 names (ReFS, or 8.3 names switched off): the Program Files folder,
    // only read here, is named instead. The rule wants a last part, not a file: a folder named without a trailing
    // separator has one.
    char programs [MAX_PATH] ;
    char programsShort [MAX_PATH] ;
    char programsLong [MAX_PATH] ;
    DWORD p = GetEnvironmentVariableA ("ProgramFiles", programs, sizeof (programs)) ;
    DWORD ps = p > 0 && p < sizeof (programs) ? GetShortPathNameA (programs, programsShort, sizeof (programsShort)) : 0 ;
    DWORD pl = p > 0 && p < sizeof (programs) ? GetLongPathNameA (programs, programsLong, sizeof (programsLong)) : 0 ;
    if (ps > 0 && ps < sizeof (programsShort) && pl > 0 && pl < sizeof (programsLong) && _stricmp (programsShort, programsLong) != 0)
    {
      CHECK_CONTEXT ("the short 8.3 name of the Program Files folder (%s)", programsShort) ;
      CHECK_EQ (UnderlayFileKey (programsShort), LowerAZ (programsLong)) ;
    }
    else
      printf ("     NOT CHECKED: neither the temporary folder's volume nor the Program Files folder gives an 8.3 name\n") ;
  }

  CHECK_CONTEXT ("a file that does not exist: no key") ;
  CHECK_EQ (UnderlayFileKey ((folder.Path () + "\\missing.pov").c_str ()), std::string ()) ;
  CHECK_CONTEXT ("an empty name and NULL: no key") ;
  CHECK_EQ (UnderlayFileKey (""), std::string ()) ;
  CHECK_EQ (UnderlayFileKey (NULL), std::string ()) ;
  CHECK_CONTEXT ("a name with no file part (a folder ending in a separator): no key") ;
  CHECK_EQ (UnderlayFileKey ((folder.Path () + "\\").c_str ()), std::string ()) ;
}

UnderlayJob MakeJob (unsigned id, const char *main, bool running)
{
  UnderlayJob j ;
  j.Id = id ;
  j.Main = main ;
  j.Running = running ;
  return (j) ;
}

std::set<std::string> Keys (const char *a, const char *b = NULL, const char *c = NULL)
{
  std::set<std::string> s ;
  if (a != NULL)
    s.insert (a) ;
  if (b != NULL)
    s.insert (b) ;
  if (c != NULL)
    s.insert (c) ;
  return (s) ;
}

const char  KeyA [] = "c:\\scenes\\spheres.pov" ;
const char  KeyI [] = "c:\\scenes\\palette.inc" ;
const char  KeyX [] = "c:\\scenes\\unread.inc" ;
const char  KeyB [] = "c:\\scenes\\rings.pov" ;

TEST_GROUP (UnderlayOwner)
{
  UnderlayOwner o ;
  CHECK_CONTEXT ("an owner never followed has no files") ;
  CHECK (!o.Valid) ;
  CHECK (!UnderlayOwnerHas (o, KeyA)) ;

  // the render of A starts (job 1); its picture comes (generation 5) before its files read are copied
  UnderlayJob a = MakeJob (1, KeyA, true) ;
  CHECK_CONTEXT ("a new generation without the files read: the owner is the job, its main scene only") ;
  CHECK (UnderlayOwnerWantsReadFiles (o, 5, a)) ;
  CHECK (UnderlayOwnerFollow (&o, 5, a, NULL)) ;
  CHECK (o.Valid && o.Generation == 5 && o.Job == 1 && !o.ReadKnown) ;
  CHECK (UnderlayOwnerHas (o, KeyA)) ;
  CHECK (!UnderlayOwnerHas (o, KeyI)) ;
  CHECK (!UnderlayOwnerHas (o, KeyB)) ;
  CHECK_CONTEXT ("the empty key belongs to no picture") ;
  CHECK (!UnderlayOwnerHas (o, std::string ())) ;

  // the same generation, the job still running: its files read are taken (A read itself and I; X was not read)
  CHECK_CONTEXT ("the same generation, the owner's job running: the files read are wanted and taken") ;
  CHECK (UnderlayOwnerWantsReadFiles (o, 5, a)) ;
  std::set<std::string> readA = Keys (KeyA, KeyI) ;
  CHECK (UnderlayOwnerFollow (&o, 5, a, &readA)) ;
  CHECK (o.ReadKnown) ;
  CHECK (UnderlayOwnerHas (o, KeyA)) ;
  CHECK (UnderlayOwnerHas (o, KeyI)) ;
  CHECK (!UnderlayOwnerHas (o, KeyX)) ;
  CHECK (!UnderlayOwnerHas (o, KeyB)) ;
  CHECK_CONTEXT ("the same files again: nothing changes") ;
  CHECK (!UnderlayOwnerFollow (&o, 5, a, &readA)) ;
  CHECK_CONTEXT ("a file read late joins the picture while the job runs") ;
  std::set<std::string> readA2 = Keys (KeyA, KeyI, KeyX) ;
  CHECK (UnderlayOwnerFollow (&o, 5, a, &readA2)) ;
  CHECK (UnderlayOwnerHas (o, KeyX)) ;

  // the job ends: no more files taken for it
  a.Running = false ;
  CHECK_CONTEXT ("the owner's job ended: no files wanted, none taken") ;
  CHECK (!UnderlayOwnerWantsReadFiles (o, 5, a)) ;
  std::set<std::string> other = Keys (KeyB) ;
  CHECK (!UnderlayOwnerFollow (&o, 5, a, &other)) ;
  CHECK (UnderlayOwnerHas (o, KeyX) && !UnderlayOwnerHas (o, KeyB)) ;

  // the render of B starts (job 2) and fails before it has a picture: the generation stays, so does the owner
  UnderlayJob b = MakeJob (2, KeyB, true) ;
  CHECK_CONTEXT ("a render started, no new picture: the owner stays A's") ;
  CHECK (!UnderlayOwnerWantsReadFiles (o, 5, b)) ;
  CHECK (!UnderlayOwnerFollow (&o, 5, b, &other)) ;
  CHECK (o.Job == 1 && UnderlayOwnerHas (o, KeyA) && UnderlayOwnerHas (o, KeyI) && !UnderlayOwnerHas (o, KeyB)) ;

  // B's picture comes (generation 6): everything of A's goes
  CHECK_CONTEXT ("a new generation: the owner becomes the job in hand, nothing of the one before kept") ;
  CHECK (UnderlayOwnerWantsReadFiles (o, 6, b)) ;
  std::set<std::string> readB = Keys (KeyB) ;
  CHECK (UnderlayOwnerFollow (&o, 6, b, &readB)) ;
  CHECK (o.Generation == 6 && o.Job == 2 && o.Main == KeyB && o.ReadKnown) ;
  CHECK (UnderlayOwnerHas (o, KeyB)) ;
  CHECK (!UnderlayOwnerHas (o, KeyA)) ;
  CHECK (!UnderlayOwnerHas (o, KeyI)) ;
  CHECK (!UnderlayOwnerHas (o, KeyX)) ;

  // a generation that moves with no render started (job 0): an owner with no files, and none taken
  UnderlayOwner z ;
  UnderlayJob none ;
  CHECK_CONTEXT ("no render started (job 0): no files wanted; the owner has no files") ;
  CHECK (!UnderlayOwnerWantsReadFiles (z, 1, none)) ;
  CHECK (UnderlayOwnerFollow (&z, 1, none, &readA)) ;
  CHECK (z.Valid && !z.ReadKnown && z.Read.empty ()) ;
  CHECK (!UnderlayOwnerHas (z, KeyA)) ;
  CHECK_CONTEXT ("a NULL owner: nothing happens") ;
  CHECK (!UnderlayOwnerFollow (NULL, 1, a, &readA)) ;
}

TEST_GROUP (UnderlayJobHas)
{
  UnderlayJob a = MakeJob (3, KeyA, true) ;
  std::set<std::string> none ;
  std::set<std::string> read = Keys (KeyA, KeyI) ;

  CHECK_CONTEXT ("before any file is read: the main scene only") ;
  CHECK (UnderlayJobHas (a, none, KeyA)) ;
  CHECK (!UnderlayJobHas (a, none, KeyI)) ;
  CHECK_CONTEXT ("a file read so far belongs; one not read, or another scene, does not") ;
  CHECK (UnderlayJobHas (a, read, KeyI)) ;
  CHECK (!UnderlayJobHas (a, read, KeyX)) ;
  CHECK (!UnderlayJobHas (a, read, KeyB)) ;
  CHECK_CONTEXT ("the empty key belongs to nothing") ;
  CHECK (!UnderlayJobHas (a, read, std::string ())) ;
  CHECK_CONTEXT ("no render started (job 0): nothing belongs, the files read neither") ;
  UnderlayJob z ;
  z.Main = KeyA ;
  CHECK (!UnderlayJobHas (z, read, KeyA)) ;
  CHECK (!UnderlayJobHas (z, read, KeyI)) ;
  CHECK_CONTEXT ("a job that has ended still answers for its files (the window may be asked for late)") ;
  a.Running = false ;
  CHECK (UnderlayJobHas (a, read, KeyI)) ;
}

TEST_GROUP (UnderlayEarlier)
{
  UnderlayOwner o ;
  UnderlayJob a = MakeJob (1, KeyA, true) ;

  CHECK_CONTEXT ("a picture whose files did not change is not earlier") ;
  CHECK (UnderlayOwnerFollow (&o, 1, a, NULL)) ;
  CHECK (!UnderlayOwnerEarlier (o)) ;

  // I's text changes before A's files read are known: recorded, but I does not belong to the picture yet
  CHECK_CONTEXT ("a change to a file not (yet) known to belong: not earlier") ;
  UnderlayTextChanged (&a, &o, KeyI) ;
  CHECK (a.Changed.count (KeyI) == 1 && o.Changed.count (KeyI) == 1) ;
  CHECK (!UnderlayOwnerEarlier (o)) ;
  CHECK_CONTEXT ("I turns out to be read: the picture is earlier") ;
  std::set<std::string> readA = Keys (KeyA, KeyI) ;
  CHECK (UnderlayOwnerFollow (&o, 1, a, &readA)) ;
  CHECK (UnderlayOwnerEarlier (o)) ;

  UnderlayOwner p ;
  UnderlayJob a2 = MakeJob (2, KeyA, true) ;
  CHECK_CONTEXT ("a change to a file the render did not read: not earlier") ;
  CHECK (UnderlayOwnerFollow (&p, 2, a2, &readA)) ;
  UnderlayTextChanged (&a2, &p, KeyX) ;
  UnderlayTextChanged (&a2, &p, KeyB) ;
  CHECK (!UnderlayOwnerEarlier (p)) ;
  CHECK_CONTEXT ("a change to the main scene: earlier") ;
  UnderlayTextChanged (&a2, &p, KeyA) ;
  CHECK (UnderlayOwnerEarlier (p)) ;

  CHECK_CONTEXT ("an empty key changes nothing") ;
  size_t before = p.Changed.size () ;
  UnderlayTextChanged (&a2, &p, std::string ()) ;
  CHECK_EQ (p.Changed.size (), before) ;

  // the job's changes go with it into the owner: a file open with changes when the render started, or changed while
  // it ran before its picture came, makes the picture earlier from the start
  UnderlayJob a3 = MakeJob (3, KeyA, true) ;
  a3.Changed.insert (KeyI) ;
  CHECK_CONTEXT ("changes the job had when its picture came: the new owner is earlier at once") ;
  CHECK (UnderlayOwnerFollow (&p, 3, a3, &readA)) ;
  CHECK (UnderlayOwnerEarlier (p)) ;

  // a new picture clears the mark
  UnderlayJob a4 = MakeJob (4, KeyA, true) ;
  CHECK_CONTEXT ("a new generation from a job with no changes: not earlier") ;
  CHECK (UnderlayOwnerFollow (&p, 4, a4, &readA)) ;
  CHECK (p.Changed.empty ()) ;
  CHECK (!UnderlayOwnerEarlier (p)) ;

  CHECK_CONTEXT ("no render started and no owner: nothing recorded") ;
  UnderlayJob none ;
  UnderlayOwner q ;
  UnderlayTextChanged (&none, &q, KeyA) ;
  CHECK (none.Changed.empty () && q.Changed.empty ()) ;
  UnderlayTextChanged (NULL, NULL, KeyA) ;
  CHECK (true) ;
}

}
// end of the anonymous namespace
