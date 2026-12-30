//******************************************************************************
///
/// @file tests/windows/test_dpi.cpp
///
/// Tests of the DPI pixel scaling in windows/pvdpi.cpp: ScaleForDpi and
/// UnscaleForDpi.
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

#include "pvdpi.h"

#include "check.h"

// The rule (pvdpi.h): ScaleForDpi turns a size in 96-DPI pixels into pixels at Dpi, UnscaleForDpi the reverse, each
// with MulDiv, that is Pixels * Dpi / 96 (or Pixels * 96 / Dpi) rounded to the nearest whole pixel, a half rounded away
// from zero. A Dpi of 0 or less is not a DPI the system reports; both functions then take it as 96 (no scaling).
// The expected values below are worked out by hand from that rule.

namespace
{

struct DpiCase
{
  int         Pixels ;
  int         Dpi ;
  int         Expected ;
} ;

const DpiCase ScaleCases [] =
{
  // 96 DPI (100%): no change
  {        0,  96,        0 },
  {        1,  96,        1 },
  {      100,  96,      100 },
  {       -5,  96,       -5 },
  {    12345,  96,    12345 },
  // 120 DPI (125%)
  {        1, 120,        1 },     // 1.25
  {        2, 120,        3 },     // 2.5, half away from zero
  {        3, 120,        4 },     // 3.75
  {       10, 120,       13 },     // 12.5
  {       16, 120,       20 },
  {       -2, 120,       -3 },     // -2.5, half away from zero
  // 144 DPI (150%)
  {        1, 144,        2 },     // 1.5
  {        3, 144,        5 },     // 4.5
  {       16, 144,       24 },
  {       -1, 144,       -2 },     // -1.5
  // 168 DPI (175%)
  {        2, 168,        4 },     // 3.5
  {        4, 168,        7 },
  {       10, 168,       18 },     // 17.5
  // 192 DPI (200%) and 288 DPI (300%)
  {        7, 192,       14 },
  {       -3, 192,       -6 },
  {        5, 288,       15 },
  // below 96 DPI
  {        1,  72,        1 },     // 0.75
  {        3,  72,        2 },     // 2.25
  {       10,  72,        8 },     // 7.5
  {        1,  48,        1 },     // 0.5
  {       -1,  48,       -1 },     // -0.5
  // a large size: the product does not overflow 32 bits in MulDiv
  { 30000000, 192, 60000000 },
  // no DPI known: taken as 96
  {       17,   0,       17 },
  {       17, -120,      17 },
} ;

const DpiCase UnscaleCases [] =
{
  // 96 DPI: no change
  {        0,  96,        0 },
  {       77,  96,       77 },
  {      -77,  96,      -77 },
  // 120 DPI
  {      125, 120,      100 },
  {        1, 120,        1 },     // 0.8
  {        2, 120,        2 },     // 1.6
  {        3, 120,        2 },     // 2.4
  {       -3, 120,       -2 },     // -2.4
  // 144 DPI
  {      150, 144,      100 },
  {        4, 144,        3 },     // 2.667
  {        5, 144,        3 },     // 3.333
  // 192 DPI
  {      200, 192,      100 },
  {        1, 192,        1 },     // 0.5, half away from zero
  {        3, 192,        2 },     // 1.5
  {       -1, 192,       -1 },     // -0.5
  // 168 DPI and below 96 DPI
  {      175, 168,      100 },
  {        7, 168,        4 },
  {        5,  48,       10 },
  // a large size
  { 60000000, 192, 30000000 },
  // no DPI known: taken as 96
  {       17,   0,       17 },
} ;

const int RoundTripDpis [] = { 96, 120, 144, 168, 192, 240, 288, 384 } ;

} // namespace

TEST_GROUP (DpiScale)
{
  for (size_t i = 0 ; i < sizeof (ScaleCases) / sizeof (ScaleCases [0]) ; i++)
  {
    const DpiCase& c = ScaleCases [i] ;
    CHECK_CONTEXT ("ScaleForDpi (%d, %d)", c.Pixels, c.Dpi) ;
    CHECK_EQ (ScaleForDpi (c.Pixels, c.Dpi), c.Expected) ;
  }
}

TEST_GROUP (DpiUnscale)
{
  for (size_t i = 0 ; i < sizeof (UnscaleCases) / sizeof (UnscaleCases [0]) ; i++)
  {
    const DpiCase& c = UnscaleCases [i] ;
    CHECK_CONTEXT ("UnscaleForDpi (%d, %d)", c.Pixels, c.Dpi) ;
    CHECK_EQ (UnscaleForDpi (c.Pixels, c.Dpi), c.Expected) ;
  }
}

// At 96 DPI or more, scaling up and back gives the size back: the rounding error of ScaleForDpi is at most half a pixel
// at Dpi, which is at most half a 96-DPI pixel, and less than that above 96 DPI. Scaling never makes a larger size
// smaller (monotonic). One check per DPI, each over sizes -300 to 300; the context names the first size that fails.
TEST_GROUP (DpiRoundTrip)
{
  for (size_t d = 0 ; d < sizeof (RoundTripDpis) / sizeof (RoundTripDpis [0]) ; d++)
  {
    int dpi = RoundTripDpis [d] ;
    int firstBad = 0 ;
    int bad = 0 ;
    for (int px = -300 ; px <= 300 ; px++)
    {
      if (UnscaleForDpi (ScaleForDpi (px, dpi), dpi) != px)
      {
        if (bad++ == 0)
          firstBad = px ;
      }
    }
    CHECK_CONTEXT ("round trip at %d DPI, first size that fails %d", dpi, firstBad) ;
    CHECK_EQ (bad, 0) ;

    int notMonotonic = 0 ;
    for (int px = -300 ; px < 300 ; px++)
      if (ScaleForDpi (px + 1, dpi) < ScaleForDpi (px, dpi))
        notMonotonic++ ;
    CHECK_CONTEXT ("ScaleForDpi monotonic at %d DPI", dpi) ;
    CHECK_EQ (notMonotonic, 0) ;
  }
}

// A window's frame is what Windows' measures for it add up to: on each side the border that can be pulled and the padding
// around it, at the top the title bar as well. Without AdjustWindowRectExForDpi it is known for the system DPI only.
TEST_GROUP (DpiFrame)
{
  const int PaddedBorder = 92 ;                     // SM_CXPADDEDBORDER, which the headers have from Windows Vista on
  const bool every = GetProcAddress (GetModuleHandleA ("user32.dll"), "AdjustWindowRectExForDpi") != NULL ;

  for (int dpi : RoundTripDpis)
  {
    RECT frame = { -1, -1, -1, -1 } ;
    if (!every && dpi != DpiForSystem ())
      continue ;
    CHECK_CONTEXT ("at %d dpi", dpi) ;
    WindowFrameForDpi (&frame, WS_OVERLAPPEDWINDOW, dpi) ;
    const int border = SystemMetricForDpi (SM_CXSIZEFRAME, dpi) + SystemMetricForDpi (PaddedBorder, dpi) ;
    CHECK (border > 0) ;
    CHECK_EQ (frame.left, border) ;
    CHECK_EQ (frame.right, border) ;
    CHECK_EQ (frame.bottom, border) ;
    CHECK_EQ (frame.top, border + SystemMetricForDpi (SM_CYCAPTION, dpi)) ;
  }
}
