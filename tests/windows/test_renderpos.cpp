//******************************************************************************
///
/// @file tests/windows/test_renderpos.cpp
///
/// Tests of the render window's placement in windows/renderpos.h.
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

#include "renderpos.h"

#include "check.h"

using namespace povwin ;

// Every expected value below is worked out by hand from the rules in renderpos.h's comments. Rectangles are
// { left, top, right, bottom } with right and bottom exclusive, as Windows has them. Unless a row says otherwise the
// render window's drawn frame is 640 x 480. A placement is written "(x,y) right" or "(x,y) left" (the top-left corner
// PlaceBeside returns and the side it reports), or "none" when PlaceBeside returns false.

namespace
{

// ---------------------------------------------------------------------------------------------------------------
// Monitor layouts. Index 0 is listed first; where a rule ends in a tie, the first monitor listed wins.

struct Layout
{
  const char          *Name ;
  const RenderMonitor *Monitors ;
  int                 Count ;
} ;

// One 1920 x 1080 monitor with a 40-pixel taskbar at the bottom.
const RenderMonitor OneMonitors [] =
{
  { { 0, 0, 1920, 1080 }, { 0, 0, 1920, 1040 } },
} ;

// Two 1920 x 1080 monitors side by side; the taskbar only on the first (left) one.
const RenderMonitor SideBySideMonitors [] =
{
  { {    0, 0, 1920, 1080 }, {    0, 0, 1920, 1040 } },
  { { 1920, 0, 3840, 1080 }, { 1920, 0, 3840, 1080 } },
} ;

// The primary (with the taskbar) and one of the same size above it.
const RenderMonitor StackedMonitors [] =
{
  { { 0,     0, 1920, 1080 }, { 0,     0, 1920, 1040 } },
  { { 0, -1080, 1920,    0 }, { 0, -1080, 1920,    0 } },
} ;

// A 2560 x 1440 primary with a 48-pixel taskbar at the bottom, a 1920 x 1080 monitor to its left (200 pixels lower)
// and a 1920 x 1200 monitor above it: negative coordinates on both axes, and space in the bounding rectangle that no
// monitor shows (above the left one, left of the upper one).
const RenderMonitor NegativeMonitors [] =
{
  { {     0,     0, 2560, 1440 }, {     0,     0, 2560, 1392 } },
  { { -1920,   200,    0, 1280 }, { -1920,   200,    0, 1280 } },
  { {     0, -1200, 1920,    0 }, {     0, -1200, 1920,    0 } },
} ;

// Different sizes and work areas: a 2560 x 1440 primary with a 64-pixel taskbar at the LEFT, and a smaller
// 1280 x 1024 monitor to its right with a 40-pixel bar at its bottom.
const RenderMonitor MixedMonitors [] =
{
  { {    0, 0, 2560, 1440 }, {   64, 0, 2560, 1440 } },
  { { 2560, 0, 3840, 1024 }, { 2560, 0, 3840,  984 } },
} ;

// Two 1920 x 1080 monitors with a 200-pixel gap between them that no monitor shows.
const RenderMonitor GapMonitors [] =
{
  { {    0, 0, 1920, 1080 }, {    0, 0, 1920, 1040 } },
  { { 2120, 0, 4040, 1080 }, { 2120, 0, 4040, 1080 } },
} ;

// An L: the primary, and a second monitor above and to the right of it, touching only at the corner (1920, 0). The
// bounding rectangle holds two empty quarters: above the primary and below the second.
const RenderMonitor LShapeMonitors [] =
{
  { {    0,     0, 1920, 1080 }, {    0,     0, 1920, 1040 } },
  { { 1920, -1080, 3840,    0 }, { 1920, -1080, 3840,    0 } },
} ;

const Layout One        = { "one monitor",                 OneMonitors,        1 } ;
const Layout SideBySide = { "two side by side",            SideBySideMonitors, 2 } ;
const Layout Stacked    = { "one above the other",         StackedMonitors,    2 } ;
const Layout Negative   = { "left of and above primary",   NegativeMonitors,   3 } ;
const Layout Mixed      = { "different sizes and bars",    MixedMonitors,      2 } ;
const Layout Gap        = { "gap between monitors",        GapMonitors,        2 } ;
const Layout LShape     = { "L-shaped, empty corners",     LShapeMonitors,     2 } ;

// ---------------------------------------------------------------------------------------------------------------
// Text forms of results, so that one check covers a whole result and a failure shows it whole.

std::string PlacedText (bool ok, const POINT &p, bool right)
{
  if (!ok)
    return ("none") ;
  char buffer [64] ;
  snprintf (buffer, sizeof (buffer), "(%ld,%ld) %s", (long) p.x, (long) p.y, right ? "right" : "left") ;
  return (buffer) ;
}

std::string RectText (const char *verb, const RECT &r)
{
  char buffer [96] ;
  snprintf (buffer, sizeof (buffer), "%s {%ld,%ld,%ld,%ld}", verb, (long) r.left, (long) r.top, (long) r.right, (long) r.bottom) ;
  return (buffer) ;
}

std::string Place (const Layout &l, const RECT &main, int width, int height, int side, int gap, int shift)
{
  POINT p = { -12345, -12345 } ;
  bool right = false ;
  bool ok = PlaceBeside (main, width, height, side, gap, shift, l.Monitors, l.Count, &p, &right) ;
  return (PlacedText (ok, p, right)) ;
}

const char *SideName (int side)
{
  return (side == rsMostRoom ? "more room" : side == rsLeft ? "left" : side == rsRight ? "right" : "?") ;
}

// ---------------------------------------------------------------------------------------------------------------
// OverlapArea: the area two rectangles share, 0 when they do not overlap (touching edges share nothing).

struct OverlapCase
{
  const char  *What ;
  RECT        A ;
  RECT        B ;
  int         Expected ;
} ;

const OverlapCase OverlapCases [] =
{
  { "corner overlap 50 x 50",           { 0, 0, 100, 100 },   { 50, 50, 150, 150 },   2500 },
  { "the same rectangle",               { 0, 0, 100, 100 },   { 0, 0, 100, 100 },    10000 },
  { "one inside the other",             { 0, 0, 100, 100 },   { 25, 25, 75, 75 },     2500 },
  { "a strip across (10 x 100)",        { 0, 0, 100, 100 },   { 50, -50, 60, 150 },   1000 },
  { "touching at x = 100",              { 0, 0, 100, 100 },   { 100, 0, 200, 100 },      0 },
  { "touching at y = 100",              { 0, 0, 100, 100 },   { 0, 100, 100, 200 },      0 },
  { "touching at a corner",             { 0, 0, 100, 100 },   { 100, 100, 200, 200 },    0 },
  { "one pixel shared",                 { 0, 0, 100, 100 },   { 99, 99, 200, 200 },      1 },
  { "far apart",                        { 0, 0, 100, 100 },   { 500, 500, 600, 600 },    0 },
  { "negative coordinates",             { -100, -100, 0, 0 }, { -50, -50, 50, 50 },   2500 },
  // a window larger than the monitor shares the whole monitor: 1920 * 1080
  { "window over a whole monitor",      { -100, -50, 2100, 1200 }, { 0, 0, 1920, 1080 }, 2073600 },
  { "window straddling two monitors",   { 1500, 100, 2300, 700 },  { 1920, 0, 3840, 1080 }, 380 * 600 },
  { "empty: zero width",                { 10, 10, 10, 50 },   { 0, 0, 100, 100 },        0 },
  { "empty: zero height",               { 10, 10, 50, 10 },   { 0, 0, 100, 100 },        0 },
  // rule assumed, not documented: an inverted rectangle (left > right) has no area, so it shares none
  { "inverted (left > right)",          { 100, 0, 50, 100 },  { 0, 0, 200, 200 },        0 },
} ;

// GapSquared: the distance between two rectangles, 0 when they touch or overlap, squared. The distance between
// [0, 100) and [101, 200) is 1: the edges are 100 and 101.

struct GapCase
{
  const char  *What ;
  RECT        A ;
  RECT        B ;
  long long   Expected ;
} ;

const GapCase GapCases [] =
{
  { "overlapping",                      { 0, 0, 100, 100 },   { 50, 50, 150, 150 },        0 },
  { "one inside the other",             { 0, 0, 100, 100 },   { 25, 25, 75, 75 },          0 },
  { "touching at x = 100",              { 0, 0, 100, 100 },   { 100, 0, 200, 100 },        0 },
  { "touching at a corner",             { 0, 0, 100, 100 },   { 100, 100, 200, 200 },      0 },
  { "1 apart across",                   { 0, 0, 100, 100 },   { 101, 0, 200, 100 },        1 },
  { "50 apart down",                    { 0, 0, 100, 100 },   { 0, 150, 100, 200 },     2500 },
  { "side by side, overlapping in y",   { 0, 0, 100, 100 },   { 130, 40, 200, 300 },     900 },
  { "3 across and 4 down: 5",           { 0, 0, 100, 100 },   { 103, 104, 200, 200 },     25 },
  { "3 left and 4 up: 5",               { 0, 0, 100, 100 },   { -50, -60, -3, -4 },       25 },
  // the gap between the monitors of the gap layout: 2120 - 1920 = 200
  { "two monitors 200 apart",           { 0, 0, 1920, 1080 }, { 2120, 0, 4040, 1080 },  40000 },
  // 100010 - 10 = 100000 across: 10^10, more than 32 bits hold
  { "far apart (10^10)",                { 0, 0, 10, 10 },     { 100010, 0, 100020, 10 }, 10000000000LL },
} ;

// MonitorOf: the monitor a rectangle overlaps most, else the nearest; -1 if there are none.

struct MonitorCase
{
  const char  *What ;
  const Layout *Where ;
  RECT        R ;
  int         Expected ;
} ;

const MonitorCase MonitorCases [] =
{
  { "inside",                                   &One,        { 100, 100, 900, 700 },        0 },
  { "partly off",                               &One,        { -300, 100, 500, 700 },       0 },
  { "wholly off: the only one",                 &One,        { 3000, 2000, 3500, 2500 },    0 },
  { "larger than the monitor",                  &One,        { -100, -50, 2100, 1200 },     0 },
  { "on the second",                            &SideBySide, { 2000, 100, 2800, 700 },      1 },
  // 1920 - 1500 = 420 wide on the first, 2300 - 1920 = 380 on the second
  { "straddling, more on the first",            &SideBySide, { 1500, 100, 2300, 700 },      0 },
  // 220 on the first, 580 on the second
  { "straddling, more on the second",           &SideBySide, { 1700, 100, 2500, 700 },      1 },
  // rule assumed, not documented: an equal overlap (320 on each) goes to the monitor listed first
  { "straddling, equal halves",                 &SideBySide, { 1600, 100, 2240, 700 },      0 },
  { "off the right of the second",              &SideBySide, { 4000, 100, 4500, 700 },      1 },
  // below the first: 1200 - 1080 = 120 down; from the second 1920 - 740 = 1180 across and 120 down
  { "below the first",                          &SideBySide, { 100, 1200, 740, 1680 },      0 },
  { "on the upper",                             &Stacked,    { 100, -1000, 900, -400 },     1 },
  // 300 rows on the upper, 500 on the lower
  { "straddling, more on the lower",            &Stacked,    { 100, -300, 900, 500 },       0 },
  { "on the left monitor",                      &Negative,   { -1800, 300, -1000, 900 },    1 },
  { "on the upper monitor",                     &Negative,   { 1000, -1100, 1800, -500 },   2 },
  { "on the primary",                           &Negative,   { 100, 100, 900, 700 },        0 },
  // above the left monitor: 500 from it (200 - (-300)); from the upper 900 across (0 - (-900)); from the primary
  // 900 across and 300 up
  { "empty corner, nearest the left one",       &Negative,   { -1500, -800, -900, -300 },   1 },
  // the bar is part of the monitor: MonitorOf goes by the whole monitor, not the work area
  { "on the primary's taskbar",                 &Mixed,      { 0, 100, 60, 500 },           0 },
  // below the smaller monitor: 76 down from it (1100 - 1024), 40 across from the larger (2600 - 2560): 40^2 < 76^2
  { "below the smaller, nearer the larger",     &Mixed,      { 2600, 1100, 3000, 1300 },    0 },
  // in the gap: 20 from the first (1940 - 1920), 5 from the second (2120 - 2115)
  { "in the gap, nearer the second",            &Gap,        { 1940, 100, 2115, 700 },      1 },
  { "in the gap, nearer the first",             &Gap,        { 1925, 100, 2110, 700 },      0 },
  // rule assumed, not documented: an equal distance (10 from each) goes to the monitor listed first
  { "in the gap, halfway",                      &Gap,        { 1930, 100, 2110, 700 },      0 },
  // in the empty quarter above the primary: 200 above it; 920 left of the second (1920 - 1000)
  { "empty quarter above the primary",          &LShape,     { 200, -800, 1000, -200 },     0 },
  // an empty rectangle overlaps nothing; it lies inside the second (distance 0) and 80 from the first
  { "a point inside the second",                &SideBySide, { 2000, 100, 2000, 100 },      1 },
} ;

// ---------------------------------------------------------------------------------------------------------------
// PlaceBeside on one monitor (work area 0..1920 x 0..1040). Room on a side is measured in the work area: on the
// left main.left - 0, on the right 1920 - main.right.

struct BesideCase
{
  const char  *What ;
  const Layout *Where ;
  RECT        Main ;
  int         Width ;
  int         Height ;
  int         Side ;
  int         GapPx ;
  int         Shift ;
  const char  *Expected ;
} ;

const BesideCase BesideOneCases [] =
{
  // room 100 on the left, 1020 on the right
  { "more room on the right",                 &One, { 100, 100, 900, 700 },    640, 480, rsMostRoom, 0, 0,    "(900,100) right" },
  // room 1000 on the left, 120 on the right: x = 1000 - 640
  { "more room on the left",                  &One, { 1000, 100, 1800, 700 },  640, 480, rsMostRoom, 0, 0,    "(360,100) left" },
  // room 660 on both sides: the right
  { "equal room: the right",                  &One, { 660, 100, 1260, 700 },   640, 480, rsMostRoom, 0, 0,    "(1260,100) right" },
  // room 661 left, 659 right: x = 661 - 640
  { "one pixel more on the left",             &One, { 661, 100, 1261, 700 },   640, 480, rsMostRoom, 0, 0,    "(21,100) left" },
  { "left asked, room there",                 &One, { 1000, 100, 1800, 700 },  640, 480, rsLeft,     0, 0,    "(360,100) left" },
  // x = 100 - 640 = -540, moved to the work area's left edge, over the main window
  { "left asked, no room",                    &One, { 100, 100, 900, 700 },    640, 480, rsLeft,     0, 0,    "(0,100) left" },
  { "right asked, room there",                &One, { 100, 100, 900, 700 },    640, 480, rsRight,    0, 0,    "(900,100) right" },
  // x = 1800, 1800 + 640 > 1920: x = 1920 - 640
  { "right asked, no room",                   &One, { 1000, 100, 1800, 700 },  640, 480, rsRight,    0, 0,    "(1280,100) right" },
  // 1280 + 640 = 1920 exactly: it fits
  { "right asked, room exactly",              &One, { 480, 100, 1280, 700 },   640, 480, rsRight,    0, 0,    "(1280,100) right" },
  { "gap 10 on the right",                    &One, { 100, 100, 900, 700 },    640, 480, rsMostRoom, 10, 0,   "(910,100) right" },
  // x = 1000 - 640 - 10
  { "gap 10 on the left",                     &One, { 1000, 100, 1800, 700 },  640, 480, rsMostRoom, 10, 0,   "(350,100) left" },
  { "gap -8 on the right: overlapping",       &One, { 100, 100, 900, 700 },    640, 480, rsMostRoom, -8, 0,   "(892,100) right" },
  // x = 1000 - 640 + 8
  { "gap -8 on the left: overlapping",        &One, { 1000, 100, 1800, 700 },  640, 480, rsMostRoom, -8, 0,   "(368,100) left" },
  { "gap 200 (the largest offered)",          &One, { 100, 100, 900, 700 },    640, 480, rsMostRoom, 200, 0,  "(1100,100) right" },
  // x = 900 - 200
  { "gap -200 (the smallest offered)",        &One, { 100, 100, 900, 700 },    640, 480, rsMostRoom, -200, 0, "(700,100) right" },
  // x = 1280 + 200 = 1480, 1480 + 640 > 1920: x = 1280
  { "gap pushes it past the edge",            &One, { 480, 100, 1280, 700 },   640, 480, rsRight,    200, 0,  "(1280,100) right" },
  { "shift 30",                               &One, { 100, 100, 900, 700 },    640, 480, rsMostRoom, 0, 30,   "(900,130) right" },
  { "shift -50",                              &One, { 100, 100, 900, 700 },    640, 480, rsMostRoom, 0, -50,  "(900,50) right" },
  // y = 100 - 200 = -100, moved to the work area's top
  { "shift -200: above the work area",        &One, { 100, 100, 900, 700 },    640, 480, rsMostRoom, 0, -200, "(900,0) right" },
  // y = 600, 600 + 480 = 1080 > 1040 (the taskbar): y = 1040 - 480
  { "shift into the taskbar",                 &One, { 100, 500, 900, 1000 },   640, 480, rsMostRoom, 0, 100,  "(900,560) right" },
  { "main at the top-left corner",            &One, { 0, 0, 800, 600 },        640, 480, rsMostRoom, 0, 0,    "(800,0) right" },
  // room 1120 on the left, 0 on the right: x = 1120 - 640
  { "main at the right edge",                 &One, { 1120, 0, 1920, 600 },    640, 480, rsMostRoom, 0, 0,    "(480,0) left" },
  // y = 440, 440 + 700 > 1040: y = 1040 - 700
  { "main at the bottom, tall render window", &One, { 100, 440, 900, 1040 },   640, 700, rsMostRoom, 0, 0,    "(900,340) right" },
  // maximised: the main window's frame is the work area; room 0 and 0: the right; x = 1920 -> 1280
  { "main maximised",                         &One, { 0, 0, 1920, 1040 },      640, 480, rsMostRoom, 0, 0,    "(1280,0) right" },
  { "main maximised, left asked",             &One, { 0, 0, 1920, 1040 },      640, 480, rsLeft,     0, 0,    "(0,0) left" },
  { "main maximised, gap 20, shift 30",       &One, { 0, 0, 1920, 1040 },      640, 480, rsMostRoom, 20, 30,  "(1280,30) right" },
  // as large as the work area: it fits, at the work area's corner
  { "render window the work area's size",     &One, { 100, 100, 900, 700 },   1920, 1040, rsMostRoom, 0, 0,   "(0,0) right" },
  { "one pixel wider than the work area",     &One, { 100, 100, 900, 700 },   1921, 480, rsMostRoom, 0, 0,    "none" },
  // 1060 fits the monitor (1080) but not its work area (1040)
  { "taller than the work area",              &One, { 100, 100, 900, 700 },    640, 1060, rsMostRoom, 0, 0,   "none" },
  // room -100 on the left, 1920 - 2100 = -180 on the right: the left; x = -740 -> 0, y = -50 -> 0
  { "main larger than the monitor",           &One, { -100, -50, 2100, 1200 }, 640, 480, rsMostRoom, 0, 0,    "(0,0) left" },
  // room -400 on the left, 1520 on the right
  { "main partly off the left",               &One, { -400, 100, 400, 700 },   640, 480, rsMostRoom, 0, 0,    "(400,100) right" },
  // main on no monitor: the nearest is used; room -1000 / 2120: the right; x = -200 -> 0
  { "main wholly off the left",               &One, { -1000, 100, -200, 700 }, 640, 480, rsMostRoom, 0, 0,    "(0,100) right" },
  // an empty main window: room 500 / 1420
  { "main window empty (a point)",            &One, { 500, 300, 500, 300 },    640, 480, rsMostRoom, 0, 0,    "(500,300) right" },
} ;

// PlaceBeside with more than one monitor: always the work area of the monitor the main window is on.

const BesideCase BesideMonitorsCases [] =
{
  // room 2000 - 1920 = 80 on the left, 3840 - 2800 = 1040 on the right
  { "main on the second",                          &SideBySide, { 2000, 100, 2800, 700 },   640, 480, rsMostRoom, 0, 0,    "(2800,100) right" },
  // x = 1950 - 640 = 1310: not onto the first monitor, but the second's left edge
  { "left asked on the second: stays on it",       &SideBySide, { 1950, 100, 2750, 700 },   640, 480, rsLeft,     0, 0,    "(1920,100) left" },
  // on the first (420 against 380): room 1500 / 1920 - 2300 = -380; x = 1500 - 640
  { "straddling, more on the first",               &SideBySide, { 1500, 100, 2300, 700 },   640, 480, rsMostRoom, 0, 0,    "(860,100) left" },
  // on the second: room 1700 - 1920 = -220 / 3840 - 2500 = 1340
  { "straddling, more on the second",              &SideBySide, { 1700, 100, 2500, 700 },   640, 480, rsMostRoom, 0, 0,    "(2500,100) right" },
  // on the first; x = 2300 is beyond its work area: 1920 - 640, over the main window, though the second has room
  { "straddling, right asked: first's edge",       &SideBySide, { 1500, 100, 2300, 700 },   640, 480, rsRight,    0, 0,    "(1280,100) right" },
  // y = 600, 600 + 480 = 1080: the second has no taskbar, so it fits
  { "second has no taskbar",                       &SideBySide, { 2000, 500, 2800, 1000 },  640, 480, rsMostRoom, 0, 100,  "(2800,600) right" },
  // the same on the first: 1080 > 1040, y = 560
  { "first has the taskbar",                       &SideBySide, { 100, 500, 900, 1000 },    640, 480, rsMostRoom, 0, 100,  "(900,560) right" },
  // room 0 and 0: the right; x = 3840 -> 3840 - 640
  { "maximised on the second",                     &SideBySide, { 1920, 0, 3840, 1080 },    640, 480, rsMostRoom, 0, 0,    "(3200,0) right" },
  { "main on the upper",                           &Stacked,    { 100, -1000, 900, -400 },  640, 480, rsMostRoom, 0, 0,    "(900,-1000) right" },
  // y = -400, -400 + 480 = 80 > 0: y = -480, it stays on the upper monitor
  { "shift toward the lower: stays on the upper",  &Stacked,    { 100, -500, 900, -100 },   640, 480, rsMostRoom, 0, 100,  "(900,-480) right" },
  // on the lower (500 rows against 300): y = -300 -> 0
  { "straddling, more on the lower",               &Stacked,    { 100, -300, 900, 500 },    640, 480, rsMostRoom, 0, 0,    "(900,0) right" },
  // on the upper (600 rows against 200): y = -600, -600 + 480 = -120, fits
  { "straddling, more on the upper",               &Stacked,    { 100, -600, 900, 200 },    640, 480, rsMostRoom, 0, 0,    "(900,-600) right" },
  // the left monitor: room -1800 + 1920 = 120 / 0 + 1000 = 1000
  { "main on the left monitor",                    &Negative,   { -1800, 300, -1000, 900 }, 640, 480, rsMostRoom, 0, 0,    "(-1000,300) right" },
  // x = -1800 - 640 = -2440 -> -1920
  { "left asked on the left monitor",              &Negative,   { -1800, 300, -1000, 900 }, 640, 480, rsLeft,     0, 0,    "(-1920,300) left" },
  // the upper monitor: room 1000 / 1920 - 1800 = 120: x = 360
  { "main on the upper monitor",                   &Negative,   { 1000, -1100, 1800, -500 }, 640, 480, rsMostRoom, 0, 0,   "(360,-1100) left" },
  // y = -1100 - 200 = -1300 -> -1200
  { "upper monitor, shift -200",                   &Negative,   { 1000, -1100, 1800, -500 }, 640, 480, rsMostRoom, 0, -200, "(360,-1200) left" },
  // y = 900, 900 + 480 = 1380 > 1280: y = 800
  { "left monitor, low main window",               &Negative,   { -1800, 900, -1000, 1250 }, 640, 480, rsMostRoom, 0, 0,   "(-1000,800) right" },
  // 1100 tall: larger than the left monitor (1080)
  { "taller than the left monitor",                &Negative,   { -1800, 300, -1000, 900 }, 640, 1100, rsMostRoom, 0, 0,   "none" },
  // the same window fits the primary's work area (1392): 100 + 1100 = 1200
  { "the same fits the primary",                   &Negative,   { 100, 100, 900, 700 },     640, 1100, rsMostRoom, 0, 0,   "(900,100) right" },
  // x = -540 -> the work area's left edge 64, right of the taskbar
  { "left asked, taskbar at the left",             &Mixed,      { 100, 100, 900, 700 },     640, 480, rsLeft,     0, 0,    "(64,100) left" },
  // room in the work area 620 - 64 = 556 / 2560 - 1950 = 610: the right (by the monitor it would be 620, the left);
  // x = 1950, 1950 + 640 > 2560: x = 1920
  { "more room measured in the work area",         &Mixed,      { 620, 100, 1950, 700 },    640, 480, rsMostRoom, 0, 0,    "(1920,100) right" },
  // room 40 / 440: the right; x = 3400 -> 3840 - 640 = 3200; y = 100, 100 + 900 > 984: y = 84
  { "smaller monitor, bar at its bottom",          &Mixed,      { 2600, 100, 3400, 900 },   640, 900, rsMostRoom, 0, 0,    "(3200,84) right" },
  // 1000 fits the smaller monitor (1024) but not its work area (984)
  { "taller than the smaller's work area",         &Mixed,      { 2600, 100, 3400, 900 },   640, 1000, rsMostRoom, 0, 0,   "none" },
  { "the same fits the larger",                    &Mixed,      { 100, 100, 900, 700 },     640, 1000, rsMostRoom, 0, 0,   "(900,100) right" },
  // on the first (220 against 180): room 1700 / -380; x = 1060
  { "straddling the gap, more on the first",       &Gap,        { 1700, 100, 2300, 700 },   640, 480, rsMostRoom, 0, 0,    "(1060,100) left" },
  // in the gap, 5 from the first, 15 from the second: room 1925 / 1920 - 2110 = -190, the left; x = 1925 - 640 =
  // 1285, but 1285 + 640 = 1925 > 1920: x = 1280
  { "in the gap, nearer the first",                &Gap,        { 1925, 100, 2110, 700 },   640, 480, rsMostRoom, 0, 0,    "(1280,100) left" },
  // in the gap, 5 from the second: room 1940 - 2120 = -180 / 4040 - 2115 = 1925; x = 2115 -> 2120
  { "in the gap, nearer the second",               &Gap,        { 1940, 100, 2115, 700 },   640, 480, rsMostRoom, 0, 0,    "(2120,100) right" },
} ;

// ---------------------------------------------------------------------------------------------------------------
// FitsBeside: x = main.right + gap (right) or main.left - width - gap (left), wholly inside the work area of the main
// window's monitor across.

struct FitsCase
{
  const char  *What ;
  const Layout *Where ;
  RECT        Main ;
  int         Width ;
  bool        Right ;
  int         GapPx ;
  bool        Expected ;
} ;

const FitsCase FitsCases [] =
{
  // 900 + 640 = 1540 <= 1920
  { "right, room",                                &One,        { 100, 100, 900, 700 },    640, true,  0,    true },
  // 100 - 640 < 0
  { "left, no room",                              &One,        { 100, 100, 900, 700 },    640, false, 0,    false },
  // 640 - 640 = 0: touches the left edge
  { "left, exactly to the edge",                  &One,        { 640, 100, 1440, 700 },   640, false, 0,    true },
  { "left, exactly, gap 1",                       &One,        { 640, 100, 1440, 700 },   640, false, 1,    false },
  // 1280 + 640 = 1920
  { "right, exactly to the edge",                 &One,        { 100, 100, 1280, 700 },   640, true,  0,    true },
  { "right, exactly, gap 1",                      &One,        { 100, 100, 1280, 700 },   640, true,  1,    false },
  // 1480 + 640 > 1920; with gap -200: 1280 + 640 = 1920
  { "right, no room",                             &One,        { 100, 100, 1480, 700 },   640, true,  0,    false },
  { "right, gap -200 makes room",                 &One,        { 100, 100, 1480, 700 },   640, true,  -200, true },
  { "maximised, right",                           &One,        { 0, 0, 1920, 1040 },      640, true,  0,    false },
  { "maximised, left",                            &One,        { 0, 0, 1920, 1040 },      640, false, 0,    false },
  { "wider than the work area",                   &One,        { 0, 0, 0, 600 },         1921, true,  0,    false },
  // 704 - 640 = 64: the work area's left edge, right of the taskbar
  { "left, to the taskbar's edge",                &Mixed,      { 704, 100, 1504, 700 },   640, false, 0,    true },
  // 700 - 640 = 60: on the monitor, but under the taskbar
  { "left, under the taskbar",                    &Mixed,      { 700, 100, 1500, 700 },   640, false, 0,    false },
  // 2560 - 640 = 1920: the second's left edge
  { "second, left to its edge",                   &SideBySide, { 2560, 100, 3200, 700 },  640, false, 0,    true },
  // 2550 - 640 = 1910: on the first monitor, which does not count
  { "second, left onto the first",                &SideBySide, { 2550, 100, 3190, 700 },  640, false, 0,    false },
  // main on the first; x = 2300 lies wholly on the second, which does not count
  { "first, right onto the second",               &SideBySide, { 1500, 100, 2300, 700 },  640, true,  0,    false },
  // main on the second; x = 1700 - 640 = 1060 lies wholly on the first, which does not count
  { "second, left onto the first (straddling)",   &SideBySide, { 1700, 100, 2500, 700 },  640, false, 0,    false },
  // main in the gap, on the second: 2115 < 2120; with gap 5: 2120
  { "in the gap, right",                          &Gap,        { 1940, 100, 2115, 700 },  640, true,  0,    false },
  { "in the gap, right, gap 5",                   &Gap,        { 1940, 100, 2115, 700 },  640, true,  5,    true },
} ;

// ---------------------------------------------------------------------------------------------------------------
// OntoAMonitor: a rectangle no monitor shows any of goes into the work area of the nearest monitor, keeping its size;
// anything else stays. Written "stays {...}" or "moved {...}" with the rectangle after the call.

struct OntoCase
{
  const char  *What ;
  const Layout *Where ;
  RECT        In ;
  const char  *Expected ;
} ;

const OntoCase OntoCases [] =
{
  { "wholly on",                              &One,      { 100, 100, 740, 580 },       "stays {100,100,740,580}" },
  { "partly off the left",                    &One,      { -300, 100, 340, 580 },      "stays {-300,100,340,580}" },
  { "partly off the top",                     &One,      { 100, -200, 740, 280 },      "stays {100,-200,740,280}" },
  { "partly off the right",                   &One,      { 1700, 100, 2340, 580 },     "stays {1700,100,2340,580}" },
  // over the taskbar and off the bottom: the monitor shows part of it
  { "partly off the bottom",                  &One,      { 100, 1000, 740, 1480 },     "stays {100,1000,740,1480}" },
  { "larger than the monitor, over it",       &One,      { -100, -100, 2100, 1300 },   "stays {-100,-100,2100,1300}" },
  { "one column on",                          &One,      { 1919, 100, 2559, 580 },     "stays {1919,100,2559,580}" },
  // touching the right edge from outside: nothing shown; 1920 - 640 = 1280
  { "touching the right edge, outside",       &One,      { 1920, 100, 2560, 580 },     "moved {1280,100,1920,580}" },
  { "wholly off the left",                    &One,      { -1000, 100, -360, 580 },    "moved {0,100,640,580}" },
  { "wholly off the right",                   &One,      { 2000, 100, 2640, 580 },     "moved {1280,100,1920,580}" },
  { "wholly off the top",                     &One,      { 100, -700, 740, -220 },     "moved {100,0,740,480}" },
  // into the work area, above the taskbar: 1040 - 480 = 560
  { "wholly off the bottom",                  &One,      { 100, 1200, 740, 1680 },     "moved {100,560,740,1040}" },
  { "wholly off the bottom right",            &One,      { 2000, 1200, 2640, 1680 },   "moved {1280,560,1920,1040}" },
  { "wholly off the top left",                &One,      { -1000, -700, -360, -220 },  "moved {0,0,640,480}" },
  // rule assumed, not documented: larger than the work area (2500 x 1500), it cannot lie in it; it goes to the work
  // area's top-left corner (x = 1920 - 2500 < 0 -> 0; y = 1040 - 1500 < 0 -> 0)
  { "larger than the work area, off it",      &One,      { 2000, 0, 4500, 1500 },      "moved {0,0,2500,1500}" },
  // the empty quarter above the primary: 200 from it, 920 from the second; y -> 0
  { "empty quarter above the primary",        &LShape,   { 200, -800, 1000, -200 },    "moved {200,0,1000,600}" },
  // the empty quarter below the second: 100 from it (100 - 0), 1080 from the primary (3000 - 1920); y = 0 - 480
  { "empty quarter, nearer the second",       &LShape,   { 3000, 100, 3640, 580 },     "moved {3000,-480,3640,0}" },
  // 80 from the primary (2000 - 1920), 500 from the second; x = 1920 - 640
  { "empty quarter, nearer the primary",      &LShape,   { 2000, 500, 2640, 980 },     "moved {1280,500,1920,980}" },
  // across the corner: the part right of 1920 and above 0 is on the second
  { "across the corner, partly on",           &LShape,   { 1800, -300, 2400, -100 },   "stays {1800,-300,2400,-100}" },
  { "straddling two monitors",                &SideBySide, { 1600, 100, 2240, 580 },   "stays {1600,100,2240,580}" },
  // 5 from the first, 15 from the second; x = 1920 - 180
  { "in the gap, nearer the first",           &Gap,      { 1925, 100, 2105, 580 },     "moved {1740,100,1920,580}" },
  // 20 from the first, 5 from the second; x -> 2120
  { "in the gap, nearer the second",          &Gap,      { 1940, 100, 2115, 580 },     "moved {2120,100,2295,580}" },
  // 440 from the left monitor, 2360 from the others; x -> -1920
  { "far off the left monitor",               &Negative, { -3000, 300, -2360, 780 },   "moved {-1920,300,-1280,780}" },
  // above the left monitor, left of the upper one: 500 from the left one, 900 from the upper; y -> 200
  { "empty corner above the left monitor",    &Negative, { -1500, -800, -900, -300 },  "moved {-1500,200,-900,700}" },
  { "on the upper monitor (negative y)",      &Negative, { 100, -1100, 740, -620 },    "stays {100,-1100,740,-620}" },
  // into the work area, right of the taskbar at the left
  { "off the left, taskbar at the left",      &Mixed,    { -800, 100, -160, 580 },     "moved {64,100,704,580}" },
  // below the smaller monitor: 40 from the larger, 76 from the smaller; x = 2560 - 400
  { "below the smaller, nearer the larger",   &Mixed,    { 2600, 1100, 3000, 1300 },   "moved {2160,1100,2560,1300}" },
  // 16 from the smaller (1040 - 1024), 640 from the larger; y = 984 - 200
  { "below the smaller, nearer it",           &Mixed,    { 3200, 1040, 3600, 1240 },   "moved {3200,784,3600,984}" },
} ;

// ---------------------------------------------------------------------------------------------------------------
// LargestNewWindow: 64 pixels less than the monitor across, 48 less down; but no part that is drawn outside the work area

struct LargestCase
{
  const char    *What ;
  RenderMonitor Monitor ;
  RECT          Hidden ;
  int           Width ;
  int           Height ;
} ;

const LargestCase LargestCases [] =
{
  { "full HD at 100%, taskbar of Windows 10",   { { 0, 0, 1920, 1080 }, { 0, 0, 1920, 1040 } },  { 7, 0, 7, 7 },     1856, 1032 },
  // 1032 + 7 = 1039: the 48 pixels are the narrower
  { "the same with that of Windows 11",         { { 0, 0, 1920, 1080 }, { 0, 0, 1920, 1032 } },  { 7, 0, 7, 7 },     1856, 1032 },
  // 1020 + 9, 1008 + 11: the taskbar is higher than 48 pixels
  { "at 125%",                                  { { 0, 0, 1920, 1080 }, { 0, 0, 1920, 1020 } },  { 9, 0, 9, 9 },     1856, 1029 },
  { "at 150%",                                  { { 0, 0, 1920, 1080 }, { 0, 0, 1920, 1008 } },  { 11, 0, 11, 11 },  1856, 1019 },
  { "at 150%, all of the frame is drawn",       { { 0, 0, 1920, 1080 }, { 0, 0, 1920, 1008 } },  { 0, 0, 0, 0 },     1856, 1008 },
  { "a taskbar that hides itself",              { { 0, 0, 1920, 1080 }, { 0, 0, 1920, 1080 } },  { 7, 0, 7, 7 },     1856, 1032 },
  // 1820 + 14
  { "a wide taskbar at the left",               { { 0, 0, 1920, 1080 }, { 100, 0, 1920, 1080 } },  { 7, 0, 7, 7 },   1834, 1032 },
  { "a smaller monitor at the right",           { { 1920, 0, 3200, 1024 }, { 1920, 0, 3200, 984 } },  { 7, 0, 7, 7 },  1216, 976 },
  { "a monitor above",                          { { 0, -1200, 1920, 0 }, { 0, -1200, 1920, 0 } },  { 7, 0, 7, 7 },   1856, 1152 },
} ;

// ---------------------------------------------------------------------------------------------------------------
// ShowEdges: a window of whose frame 7 pixels at the left, the right and the bottom are not drawn. Each edge of the rest that
// no monitor shows any of comes into the work area, and what is larger than that becomes as large; a window that is seen on two
// monitors stays.

const OntoCase EdgesCases [] =
{
  { "all of it is seen",                      &One,      { 100, 100, 740, 580 },       "stays {100,100,740,580}" },
  // drawn to 1053, the taskbar begins at 1040
  { "the bottom behind the taskbar",          &One,      { 100, 600, 900, 1060 },      "moved {100,587,900,1047}" },
  { "only what is not drawn is behind it",    &One,      { 100, 587, 900, 1047 },      "stays {100,587,900,1047}" },
  { "one row behind it",                      &One,      { 100, 588, 900, 1048 },      "moved {100,587,900,1047}" },
  { "beyond the bottom",                      &One,      { 100, 700, 900, 1200 },      "moved {100,547,900,1047}" },
  { "beyond the right",                       &One,      { 1700, 100, 2340, 580 },     "moved {1287,100,1927,580}" },
  { "beyond the left",                        &One,      { -300, 100, 340, 580 },      "moved {-7,100,633,580}" },
  { "beyond the top",                         &One,      { 100, -200, 740, 280 },      "moved {100,0,740,480}" },
  { "beyond a corner",                        &One,      { 1700, 900, 2340, 1380 },    "moved {1287,567,1927,1047}" },
  { "as high as the work area",               &One,      { 100, 48, 900, 1095 },       "moved {100,0,900,1047}" },
  { "higher than the work area",              &One,      { 100, 100, 900, 1300 },      "moved {100,0,900,1047}" },
  { "as it was on a larger monitor",          &One,      { 300, 200, 3500, 2300 },     "moved {-7,0,1927,1047}" },
  // drawn 1586 pixels wide
  { "as it was on a monitor that is gone",    &One,      { 5000, 200, 6600, 1500 },    "moved {327,0,1927,1047}" },
  { "on two monitors",                        &SideBySide, { 1600, 100, 2240, 580 },   "stays {1600,100,2240,580}" },
  // the second has no taskbar: the bottom is seen there
  { "on two, the taskbar on one",             &SideBySide, { 1600, 600, 2240, 1060 },  "stays {1600,600,2240,1060}" },
  { "on two, beyond the bottom of both",      &SideBySide, { 1700, 700, 2340, 1180 },  "moved {1700,607,2340,1087}" },
  { "wider than either of two, on both",      &SideBySide, { 200, 100, 3000, 580 },    "stays {200,100,3000,580}" },
  { "the same, beyond the second",            &SideBySide, { 1000, 100, 4500, 580 },   "moved {1913,100,3847,580}" },
  { "one above the other",                    &Stacked,  { 100, -300, 740, 180 },      "stays {100,-300,740,180}" },
  // drawn from 27 on, the taskbar takes 64
  { "behind the taskbar at the left",         &Mixed,    { 20, 100, 820, 700 },        "moved {57,100,857,700}" },
  { "nearly all of it behind that",           &Mixed,    { -300, 100, 40, 700 },       "moved {57,100,397,700}" },
  // below 984 there is a docked bar, and below 1024 nothing, although the first monitor reaches farther down
  { "beyond the bottom of the smaller one",   &Mixed,    { 2600, 600, 3400, 1100 },    "moved {2600,491,3400,991}" },
} ;

} // namespace

// ---------------------------------------------------------------------------------------------------------------

TEST_GROUP (RenderPosLargestNewWindow)
{
  for (const LargestCase &c : LargestCases)
  {
    CHECK_CONTEXT ("LargestNewWindow: %s", c.What) ;
    const SIZE largest = LargestNewWindow (c.Monitor, c.Hidden) ;
    CHECK_EQ ((int) largest.cx, c.Width) ;
    CHECK_EQ ((int) largest.cy, c.Height) ;
  }
}

TEST_GROUP (RenderPosShowEdges)
{
  const RECT hidden = { 7, 0, 7, 7 } ;

  for (const OntoCase &c : EdgesCases)
  {
    RECT r = c.In ;
    bool moved = ShowEdges (&r, hidden, c.Where->Monitors, c.Where->Count) ;
    CHECK_CONTEXT ("ShowEdges, %s: %s", c.Where->Name, c.What) ;
    CHECK_EQ (RectText (moved ? "moved" : "stays", r), std::string (c.Expected)) ;
  }

  // no monitor or no rectangle: nothing moves
  RECT off = { 3000, 100, 3640, 580 } ;
  CHECK_CONTEXT ("ShowEdges, without monitors") ;
  CHECK_EQ (ShowEdges (&off, hidden, OneMonitors, 0), false) ;
  CHECK_EQ (ShowEdges (&off, hidden, NULL, 0), false) ;
  CHECK_EQ (RectText ("", off), std::string (" {3000,100,3640,580}")) ;
  CHECK_EQ (ShowEdges (NULL, hidden, OneMonitors, 1), false) ;
}

TEST_GROUP (RenderPosOverlapArea)
{
  for (size_t i = 0 ; i < sizeof (OverlapCases) / sizeof (OverlapCases [0]) ; i++)
  {
    const OverlapCase &c = OverlapCases [i] ;
    CHECK_CONTEXT ("OverlapArea: %s", c.What) ;
    CHECK_EQ (OverlapArea (c.A, c.B), c.Expected) ;
    CHECK_CONTEXT ("OverlapArea, the other way round: %s", c.What) ;
    CHECK_EQ (OverlapArea (c.B, c.A), c.Expected) ;
  }
}

TEST_GROUP (RenderPosGapSquared)
{
  for (size_t i = 0 ; i < sizeof (GapCases) / sizeof (GapCases [0]) ; i++)
  {
    const GapCase &c = GapCases [i] ;
    CHECK_CONTEXT ("GapSquared: %s", c.What) ;
    CHECK_EQ (GapSquared (c.A, c.B), c.Expected) ;
    CHECK_CONTEXT ("GapSquared, the other way round: %s", c.What) ;
    CHECK_EQ (GapSquared (c.B, c.A), c.Expected) ;
  }
}

TEST_GROUP (RenderPosMonitorOf)
{
  for (size_t i = 0 ; i < sizeof (MonitorCases) / sizeof (MonitorCases [0]) ; i++)
  {
    const MonitorCase &c = MonitorCases [i] ;
    CHECK_CONTEXT ("MonitorOf, %s: %s", c.Where->Name, c.What) ;
    CHECK_EQ (MonitorOf (c.R, c.Where->Monitors, c.Where->Count), c.Expected) ;
  }

  // only the first Count monitors are looked at: on the second, but only the first is listed
  RECT onSecond = { 2000, 100, 2800, 700 } ;
  CHECK_CONTEXT ("MonitorOf with the count 1 of two side by side") ;
  CHECK_EQ (MonitorOf (onSecond, SideBySideMonitors, 1), 0) ;
}

TEST_GROUP (RenderPosPlaceBesideOne)
{
  for (size_t i = 0 ; i < sizeof (BesideOneCases) / sizeof (BesideOneCases [0]) ; i++)
  {
    const BesideCase &c = BesideOneCases [i] ;
    CHECK_CONTEXT ("PlaceBeside, %s, %d x %d, %s, gap %d, shift %d: %s", c.Where->Name, c.Width, c.Height,
                   SideName (c.Side), c.GapPx, c.Shift, c.What) ;
    CHECK_EQ (Place (*c.Where, c.Main, c.Width, c.Height, c.Side, c.GapPx, c.Shift), std::string (c.Expected)) ;
  }
}

TEST_GROUP (RenderPosPlaceBesideMonitors)
{
  for (size_t i = 0 ; i < sizeof (BesideMonitorsCases) / sizeof (BesideMonitorsCases [0]) ; i++)
  {
    const BesideCase &c = BesideMonitorsCases [i] ;
    CHECK_CONTEXT ("PlaceBeside, %s, %d x %d, %s, gap %d, shift %d: %s", c.Where->Name, c.Width, c.Height,
                   SideName (c.Side), c.GapPx, c.Shift, c.What) ;
    CHECK_EQ (Place (*c.Where, c.Main, c.Width, c.Height, c.Side, c.GapPx, c.Shift), std::string (c.Expected)) ;
  }
}

TEST_GROUP (RenderPosFitsBeside)
{
  for (size_t i = 0 ; i < sizeof (FitsCases) / sizeof (FitsCases [0]) ; i++)
  {
    const FitsCase &c = FitsCases [i] ;
    CHECK_CONTEXT ("FitsBeside, %s, width %d, %s, gap %d: %s", c.Where->Name, c.Width, c.Right ? "right" : "left",
                   c.GapPx, c.What) ;
    CHECK_EQ (FitsBeside (c.Main, c.Width, c.Right, c.GapPx, c.Where->Monitors, c.Where->Count), c.Expected) ;
  }
}

TEST_GROUP (RenderPosOntoAMonitor)
{
  for (size_t i = 0 ; i < sizeof (OntoCases) / sizeof (OntoCases [0]) ; i++)
  {
    const OntoCase &c = OntoCases [i] ;
    RECT r = c.In ;
    bool moved = OntoAMonitor (&r, c.Where->Monitors, c.Where->Count) ;
    CHECK_CONTEXT ("OntoAMonitor, %s: %s", c.Where->Name, c.What) ;
    CHECK_EQ (RectText (moved ? "moved" : "stays", r), std::string (c.Expected)) ;
  }
}

// No monitors, null pointers and empty rectangles, as far as the header allows them.
TEST_GROUP (RenderPosEdgeCases)
{
  RECT        main = { 100, 100, 900, 700 } ;
  POINT       p ;
  bool        right ;

  // MonitorOf: -1 when there are none; it reads no monitor when the count is 0, so a null list is allowed
  CHECK_CONTEXT ("MonitorOf, count 0") ;
  CHECK_EQ (MonitorOf (main, OneMonitors, 0), -1) ;
  CHECK_CONTEXT ("MonitorOf, null list, count 0") ;
  CHECK_EQ (MonitorOf (main, NULL, 0), -1) ;
  CHECK_CONTEXT ("MonitorOf, negative count") ;
  CHECK_EQ (MonitorOf (main, OneMonitors, -1), -1) ;

  // PlaceBeside: false with nothing placed when there is no monitor; the point and the side keep what they held
  p.x = -7 ;
  p.y = -7 ;
  right = true ;
  CHECK_CONTEXT ("PlaceBeside, count 0") ;
  CHECK_EQ (PlaceBeside (main, 640, 480, rsMostRoom, 0, 0, OneMonitors, 0, &p, &right), false) ;
  CHECK_CONTEXT ("PlaceBeside, count 0: nothing placed") ;
  CHECK_EQ (PlacedText (true, p, right), std::string ("(-7,-7) right")) ;
  CHECK_CONTEXT ("PlaceBeside, null list, count 0") ;
  CHECK_EQ (PlaceBeside (main, 640, 480, rsMostRoom, 0, 0, NULL, 0, &p, &right), false) ;

  // too large: false with nothing placed
  p.x = -7 ;
  p.y = -7 ;
  right = false ;
  CHECK_CONTEXT ("PlaceBeside, larger than the work area: nothing placed") ;
  CHECK_EQ (PlaceBeside (main, 2000, 480, rsRight, 0, 0, OneMonitors, 1, &p, &right), false) ;
  CHECK_EQ (PlacedText (true, p, right), std::string ("(-7,-7) left")) ;

  // the side is optional (OnRight defaults to NULL)
  p.x = -7 ;
  p.y = -7 ;
  CHECK_CONTEXT ("PlaceBeside without OnRight") ;
  CHECK_EQ (PlaceBeside (main, 640, 480, rsMostRoom, 0, 0, OneMonitors, 1, &p), true) ;
  CHECK_EQ (PlacedText (true, p, true), std::string ("(900,100) right")) ;

  // rule assumed, not documented: without a point to put the result in nothing is placed and the result is false
  CHECK_CONTEXT ("PlaceBeside, null TopLeft") ;
  CHECK_EQ (PlaceBeside (main, 640, 480, rsMostRoom, 0, 0, OneMonitors, 1, NULL, &right), false) ;

  // FitsBeside: no monitor, nothing fits
  CHECK_CONTEXT ("FitsBeside, count 0") ;
  CHECK_EQ (FitsBeside (main, 640, true, 0, OneMonitors, 0), false) ;
  CHECK_CONTEXT ("FitsBeside, null list, count 0") ;
  CHECK_EQ (FitsBeside (main, 640, true, 0, NULL, 0), false) ;

  // OntoAMonitor: no monitor or no rectangle: nothing moves
  RECT off = { 3000, 100, 3640, 580 } ;
  CHECK_CONTEXT ("OntoAMonitor, count 0") ;
  CHECK_EQ (OntoAMonitor (&off, OneMonitors, 0), false) ;
  CHECK_EQ (RectText ("", off), std::string (" {3000,100,3640,580}")) ;
  CHECK_CONTEXT ("OntoAMonitor, null list, count 0") ;
  CHECK_EQ (OntoAMonitor (&off, NULL, 0), false) ;
  CHECK_CONTEXT ("OntoAMonitor, null rectangle") ;
  CHECK_EQ (OntoAMonitor (NULL, OneMonitors, 1), false) ;

  // An empty rectangle inside the work area: no monitor shows any of it, and the work area already holds it, so its
  // place does not change. Whether the result is then true or false the header leaves open: only the place is checked.
  RECT empty = { 100, 100, 100, 580 } ;
  OntoAMonitor (&empty, OneMonitors, 1) ;
  CHECK_CONTEXT ("OntoAMonitor, empty rectangle inside the work area") ;
  CHECK_EQ (RectText ("", empty), std::string (" {100,100,100,580}")) ;
}

// The ten choices for the place of the render window (the page Render Window of the preferences), driven through
// renderpos.h the way pvdisplay.cpp drives it: at a render PlaceRenderWindow calls
// PlaceBeside with the chosen side, gap and shift; when the main window moves FollowMainWindow calls PlaceBeside on
// the side the window is attached to and, once the move has ended, first FitsBeside; a window opened where it was
// last left goes through OntoAMonitor (CreateRenderWindow). Which choice calls what, and whether a render places the
// window at all, is decided in pvdisplay.cpp; these rows show where the window lands when it is placed.
namespace
{

const int RenderW = 640 ;
const int RenderH = 480 ;

std::string AtRender (const Layout &l, const RECT &main, int side, int gap, int shift)
{
  return (Place (l, main, RenderW, RenderH, side, gap, shift)) ;
}

// FollowMainWindow: on the attached side while the move goes on; after it, the chosen side when it no longer fits
std::string Follow (const Layout &l, const RECT &main, bool attachedRight, int chosenSide, bool final)
{
  int side = attachedRight ? rsRight : rsLeft ;
  if (final && !FitsBeside (main, RenderW, attachedRight, 0, l.Monitors, l.Count))
    side = chosenSide ;
  return (Place (l, main, RenderW, RenderH, side, 0, 0)) ;
}

} // namespace

TEST_GROUP (RenderPosMenuChoices)
{
  RECT left = { 100, 100, 900, 700 } ;        // room 100 on the left, 1020 on the right
  RECT rightish = { 1000, 200, 1800, 800 } ;  // room 1000 on the left, 120 on the right

  // Beside Main at the First Render: the window goes beside the main window at the session's first render
  CHECK_CONTEXT ("Beside Main at the First Render") ;
  CHECK_EQ (AtRender (One, left, rsMostRoom, 0, 0), std::string ("(900,100) right")) ;

  // Beside Main at Every Render: the main window has moved since; the next render places it beside it again
  CHECK_CONTEXT ("Beside Main at Every Render, the second render") ;
  CHECK_EQ (AtRender (One, rightish, rsMostRoom, 0, 0), std::string ("(360,200) left")) ;

  // Where It Was Last Left: no placement beside; the remembered rectangle stays where a monitor shows it ...
  RECT kept = { 2400, 300, 3040, 780 } ;
  bool moved = OntoAMonitor (&kept, SideBySideMonitors, 2) ;
  CHECK_CONTEXT ("Where It Was Last Left, on the second monitor") ;
  CHECK_EQ (RectText (moved ? "moved" : "stays", kept), std::string ("stays {2400,300,3040,780}")) ;
  // ... and comes onto the nearest monitor when it lies in space of the virtual screen that none shows
  RECT lost = { 200, -800, 840, -320 } ;
  moved = OntoAMonitor (&lost, LShapeMonitors, 2) ;
  CHECK_CONTEXT ("Where It Was Last Left, in an empty corner of the virtual screen") ;
  CHECK_EQ (RectText (moved ? "moved" : "stays", lost), std::string ("moved {200,0,840,480}")) ;

  // On the Side with More Room
  CHECK_CONTEXT ("On the Side with More Room, room on the right") ;
  CHECK_EQ (AtRender (One, left, rsMostRoom, 0, 0), std::string ("(900,100) right")) ;
  CHECK_CONTEXT ("On the Side with More Room, room on the left") ;
  CHECK_EQ (AtRender (One, rightish, rsMostRoom, 0, 0), std::string ("(360,200) left")) ;

  // On the Left: with no room, at the work area's left edge over the main window
  CHECK_CONTEXT ("On the Left, room") ;
  CHECK_EQ (AtRender (One, rightish, rsLeft, 0, 0), std::string ("(360,200) left")) ;
  CHECK_CONTEXT ("On the Left, no room") ;
  CHECK_EQ (AtRender (One, left, rsLeft, 0, 0), std::string ("(0,100) left")) ;

  // On the Right: with no room, at the work area's right edge (1920 - 640) over the main window
  CHECK_CONTEXT ("On the Right, room") ;
  CHECK_EQ (AtRender (One, left, rsRight, 0, 0), std::string ("(900,100) right")) ;
  CHECK_CONTEXT ("On the Right, no room") ;
  CHECK_EQ (AtRender (One, rightish, rsRight, 0, 0), std::string ("(1280,200) right")) ;

  // Offset ...: gap 12 and shift 40 -> x = 900 + 12, y = 100 + 40; on the left x = 1000 - 640 - 12
  CHECK_CONTEXT ("Offset, gap 12, shift 40, right") ;
  CHECK_EQ (AtRender (One, left, rsMostRoom, 12, 40), std::string ("(912,140) right")) ;
  CHECK_CONTEXT ("Offset, gap 12, shift 40, left") ;
  CHECK_EQ (AtRender (One, rightish, rsMostRoom, 12, 40), std::string ("(348,240) left")) ;
  // the extremes the dialog allows: gap -200, shift -200 -> x = 700, y = -100 -> 0
  CHECK_CONTEXT ("Offset, gap and shift at their smallest") ;
  CHECK_EQ (AtRender (One, left, rsMostRoom, RenderOffsetMin, RenderOffsetMin), std::string ("(700,0) right")) ;

  // Follow Main While Dragged: during the drag it keeps its side even without room (1920 - 640)
  RECT atEdge = { 1120, 100, 1920, 700 } ;
  RECT middle = { 300, 150, 1100, 750 } ;
  CHECK_CONTEXT ("Follow Main While Dragged, room") ;
  CHECK_EQ (Follow (One, middle, true, rsMostRoom, false), std::string ("(1100,150) right")) ;
  CHECK_CONTEXT ("Follow Main While Dragged, dragged to the right edge") ;
  CHECK_EQ (Follow (One, atEdge, true, rsMostRoom, false), std::string ("(1280,100) right")) ;

  // Follow Main After a Move (and the end of a drag): no longer fitting on its side, it is placed by the chosen side;
  // room 1120 on the left: x = 1120 - 640
  CHECK_CONTEXT ("Follow Main After a Move, no room on its side, more room chosen") ;
  CHECK_EQ (Follow (One, atEdge, true, rsMostRoom, true), std::string ("(480,100) left")) ;
  CHECK_CONTEXT ("Follow Main After a Move, no room on its side, right chosen") ;
  CHECK_EQ (Follow (One, atEdge, true, rsRight, true), std::string ("(1280,100) right")) ;
  // still fitting on the left (650 - 640 = 10), it stays there though the right has more room (670 against 650)
  RECT nearMiddle = { 650, 100, 1250, 700 } ;
  CHECK_CONTEXT ("Follow Main After a Move, still fits on its side") ;
  CHECK_EQ (Follow (One, nearMiddle, false, rsMostRoom, true), std::string ("(10,100) left")) ;
  // the main window moved to the second monitor: beside it there
  RECT onSecond = { 2000, 100, 2800, 700 } ;
  CHECK_CONTEXT ("Follow Main After a Move, onto the second monitor") ;
  CHECK_EQ (Follow (SideBySide, onSecond, true, rsMostRoom, true), std::string ("(2800,100) right")) ;

  // Don't Follow Main: FollowMainWindow returns before it calls renderpos.h; nothing here to drive.
}

// The values stored in [RenderWindow] Placement, PlacementSide and Follow, and the menu that sets them by
// "command - first command of its group": each enumeration counts 0, 1, 2 in menu order.
TEST_GROUP (RenderPosSettingValues)
{
  CHECK_CONTEXT ("RenderPlacement") ;
  CHECK_EQ ((int) rpBesideAtFirstRender, 0) ;
  CHECK_EQ ((int) rpBesideAtEveryRender, 1) ;
  CHECK_EQ ((int) rpWhereLeft, 2) ;
  CHECK_CONTEXT ("RenderSide") ;
  CHECK_EQ ((int) rsMostRoom, 0) ;
  CHECK_EQ ((int) rsLeft, 1) ;
  CHECK_EQ ((int) rsRight, 2) ;
  CHECK_CONTEXT ("RenderFollow") ;
  CHECK_EQ ((int) rfWhileMoving, 0) ;
  CHECK_EQ ((int) rfAfterMoving, 1) ;
  CHECK_EQ ((int) rfNever, 2) ;
  CHECK_CONTEXT ("gap and shift limits") ;
  CHECK_EQ (RenderOffsetMin, -200) ;
  CHECK_EQ (RenderOffsetMax, 200) ;
}

// The rules of PlaceBeside over a sweep of main windows, sizes, sides, gaps and shifts on four layouts: a placed
// window lies wholly in the work area of the main window's monitor; it is placed exactly Gap beside and Shift below
// the main window whenever that place lies wholly in the work area; it is refused exactly when it is larger than the
// work area; a side asked for is the side reported, and for "more room" the side with more room in the work area (the
// right when equal). One check per rule and layout counts the cases that break it.
TEST_GROUP (RenderPosPlaceBesideSweep)
{
  const Layout *layouts [] = { &One, &SideBySide, &Negative, &Mixed } ;
  const int     mainSizes [][2] = { { 800, 600 }, { 300, 200 } } ;
  const int     renderSizes [][2] = { { 640, 480 }, { 1200, 900 }, { 1920, 1040 }, { 2000, 500 } } ;
  const int     sides [] = { rsMostRoom, rsLeft, rsRight } ;
  const int     gaps [] = { RenderOffsetMin, -8, 0, 15, RenderOffsetMax } ;
  const int     shifts [] = { RenderOffsetMin, 0, 37, RenderOffsetMax } ;

  for (size_t li = 0 ; li < sizeof (layouts) / sizeof (layouts [0]) ; li++)
  {
    const Layout &l = *layouts [li] ;
    long outside = 0, notExact = 0, wrongRefusal = 0, wrongSide = 0, exactCases = 0 ;
    char firstBad [160] = "" ;

    for (int mi = 0 ; mi < l.Count ; mi++)
    {
      const RECT &home = l.Monitors [mi].Work ;
      for (size_t ms = 0 ; ms < sizeof (mainSizes) / sizeof (mainSizes [0]) ; ms++)
      for (int mx = home.left - 300 ; mx < home.right - 100 ; mx += 211)
      for (int my = home.top - 100 ; my < home.bottom - 100 ; my += 173)
      {
        RECT main = { mx, my, mx + mainSizes [ms][0], my + mainSizes [ms][1] } ;
        int m = MonitorOf (main, l.Monitors, l.Count) ;
        const RECT &work = l.Monitors [m].Work ;
        for (size_t rs = 0 ; rs < sizeof (renderSizes) / sizeof (renderSizes [0]) ; rs++)
        for (size_t si = 0 ; si < sizeof (sides) / sizeof (sides [0]) ; si++)
        for (size_t gi = 0 ; gi < sizeof (gaps) / sizeof (gaps [0]) ; gi++)
        for (size_t hi = 0 ; hi < sizeof (shifts) / sizeof (shifts [0]) ; hi++)
        {
          int w = renderSizes [rs][0] ;
          int h = renderSizes [rs][1] ;
          POINT p = { 0, 0 } ;
          bool right = false ;
          bool ok = PlaceBeside (main, w, h, sides [si], gaps [gi], shifts [hi], l.Monitors, l.Count, &p, &right) ;
          bool tooLarge = w > work.right - work.left || h > work.bottom - work.top ;
          bool bad = false ;
          if (ok == tooLarge)
          {
            wrongRefusal++ ;
            bad = true ;
          }
          if (ok)
          {
            if (p.x < work.left || p.x + w > work.right || p.y < work.top || p.y + h > work.bottom)
            {
              outside++ ;
              bad = true ;
            }
            int roomLeft = main.left - work.left ;
            int roomRight = work.right - main.right ;
            bool wantRight = sides [si] == rsRight || (sides [si] == rsMostRoom && roomRight >= roomLeft) ;
            if (right != wantRight)
            {
              wrongSide++ ;
              bad = true ;
            }
            int x = wantRight ? main.right + gaps [gi] : main.left - w - gaps [gi] ;
            int y = main.top + shifts [hi] ;
            if (x >= work.left && x + w <= work.right && y >= work.top && y + h <= work.bottom)
            {
              exactCases++ ;
              if (p.x != x || p.y != y)
              {
                notExact++ ;
                bad = true ;
              }
            }
          }
          if (bad && firstBad [0] == '\0')
            snprintf (firstBad, sizeof (firstBad), "main {%ld,%ld,%ld,%ld}, %d x %d, %s, gap %d, shift %d",
                      (long) main.left, (long) main.top, (long) main.right, (long) main.bottom, w, h,
                      SideName (sides [si]), gaps [gi], shifts [hi]) ;
        }
      }
    }

    CHECK_CONTEXT ("sweep on %s, first case that breaks a rule: %s", l.Name, firstBad [0] != '\0' ? firstBad : "none") ;
    CHECK_EQ (wrongRefusal, 0L) ;
    CHECK_EQ (outside, 0L) ;
    CHECK_EQ (wrongSide, 0L) ;
    CHECK_EQ (notExact, 0L) ;
    // the sweep reaches the exact-place rule often enough to mean something
    CHECK (exactCases > 100) ;
  }
}
