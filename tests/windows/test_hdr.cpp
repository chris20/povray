//******************************************************************************
///
/// @file tests/windows/test_hdr.cpp
///
/// Tests of the HDR picture and its arithmetic in windows/pvhdr.cpp that need
/// no Direct3D device: the pixels as kept, the 16-bit floats, the picture's
/// bookkeeping, the sizes kept as floats and the shader's highlight roll-off.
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

#include "pvhdr.h"

#include <cmath>
#include <limits>

#include "check.h"

using namespace povwin ;

namespace
{

const float Inf = std::numeric_limits<float>::infinity () ;
const float NaN = std::numeric_limits<float>::quiet_NaN () ;

//------------------------------------------------------------------------------------------------------------------------
// The 16-bit floats are IEEE 754 binary16: a sign bit, five bits of exponent (bias 15) and ten of mantissa; exponent 0
// holds 0 and the subnormal numbers (multiples of 2^-24), exponent 31 infinity. ToHalf takes a value Keep() gives
// (finite, 0 to MaxValue) and rounds to the nearest, ties to even (pvhdr.cpp). The codes below are worked out by hand
// from that layout.

struct HalfCase
{
  const char      *Name ;
  float           Value ;
  unsigned short  Half ;
} ;

TEST_GROUP (HdrHalfExact)
{
  static const HalfCase cases [] =
  {
    { "0",                          0.0f,                         0x0000 },
    { "1",                          1.0f,                         0x3C00 },
    { "0.5",                        0.5f,                         0x3800 },
    { "0.25",                       0.25f,                        0x3400 },
    { "1.5",                        1.5f,                         0x3E00 },
    { "2",                          2.0f,                         0x4000 },
    { "1000",                       1000.0f,                      0x63D0 },
    { "the largest, 65504",         65504.0f,                     0x7BFF },
    { "the smallest normal, 2^-14", ldexpf (1.0f, -14),           0x0400 },
    { "the smallest subnormal",     ldexpf (1.0f, -24),           0x0001 },
    { "2^-15, subnormal",           ldexpf (1.0f, -15),           0x0200 },
    { "the largest subnormal",      ldexpf (1023.0f, -24),        0x03FF },
    { "0.1, rounded down",          0.1f,                         0x2E66 },   // 1.6 * 2^-4: mantissa 614.4
    { "1/3, rounded down",          1.0f / 3.0f,                  0x3555 },   // mantissa 341.33
    { "1 + 2^-11 + 2^-20, up",      1.0f + ldexpf (1.0f, -11) + ldexpf (1.0f, -20), 0x3C01 },
    { "just below 2^-14, up",       ldexpf (1.0f, -14) - ldexpf (1.0f, -26),       0x0400 },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    CHECK_CONTEXT ("ToHalf and FromHalf of %s", cases [i].Name) ;
    CHECK_EQ (HdrPicture::ToHalf (cases [i].Value), cases [i].Half) ;
  }

  static const struct { unsigned short Half ; float Value ; } back [] =
  {
    { 0x0000, 0.0f }, { 0x3C00, 1.0f }, { 0xBC00, -1.0f }, { 0x3800, 0.5f }, { 0x4000, 2.0f }, { 0xC000, -2.0f },
    { 0x0400, ldexpf (1.0f, -14) }, { 0x0001, ldexpf (1.0f, -24) }, { 0x03FF, ldexpf (1023.0f, -24) },
    { 0x7BFF, 65504.0f }, { 0xFBFF, -65504.0f }, { 0x3555, 0.333251953125f }, { 0x2E66, 0.0999755859375f },
    { 0x7C00, Inf }, { 0xFC00, -Inf },
  } ;
  for (size_t i = 0 ; i < sizeof (back) / sizeof (back [0]) ; i++)
  {
    CHECK_CONTEXT ("FromHalf (0x%04X)", back [i].Half) ;
    CHECK_EQ (HdrPicture::FromHalf (back [i].Half), back [i].Value) ;
  }
  CHECK_CONTEXT ("FromHalf (0x8000) is minus zero") ;
  CHECK (HdrPicture::FromHalf (0x8000) == 0.0f && std::signbit (HdrPicture::FromHalf (0x8000))) ;
}

// Ties go to the even code, in the normal range and in the subnormal range alike
TEST_GROUP (HdrHalfTies)
{
  static const HalfCase cases [] =
  {
    { "1 + 2^-11, between 0x3C00 and 0x3C01",           1.0f + ldexpf (1.0f, -11),        0x3C00 },
    { "1 + 3 * 2^-11, between 0x3C01 and 0x3C02",       1.0f + ldexpf (3.0f, -11),        0x3C02 },
    { "2^-25, between 0 and 0x0001",                    ldexpf (1.0f, -25),               0x0000 },
    { "1.5 * 2^-24, between 0x0001 and 0x0002",         ldexpf (3.0f, -25),               0x0002 },
    { "2.5 * 2^-24, between 0x0002 and 0x0003",         ldexpf (5.0f, -25),               0x0002 },
    { "1022.5 * 2^-24, between 0x03FE and 0x03FF",      ldexpf (2045.0f, -25),            0x03FE },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    CHECK_CONTEXT ("ToHalf of the tie %s", cases [i].Name) ;
    CHECK_EQ (HdrPicture::ToHalf (cases [i].Value), cases [i].Half) ;
  }
}

// binary16 decoded from its definition, independently of FromHalf (exponent 31 left out)
double DecodeHalf (unsigned h)
{
  unsigned e = (h >> 10) & 31 ;
  unsigned m = h & 1023 ;
  double v = e == 0 ? ldexp ((double) m, -24) : ldexp (1.0 + m / 1024.0, (int) e - 15) ;
  return ((h & 0x8000) != 0 ? -v : v) ;
}

// the nearest binary16 to v (0 to 65504), ties to even, found from the definition: the multiple of the spacing at v's
// exponent, rounded with nearbyint (the default rounding mode rounds ties to even)
unsigned EncodeHalf (double v)
{
  if (v < ldexp (1.0, -14))
    return ((unsigned) nearbyint (v * 16777216.0)) ;
  int e ;
  frexp (v, &e) ;                                   // v = f * 2^e, f in [0.5, 1)
  double q = nearbyint (ldexp (v, 11 - e)) ;        // 1024 to 2048
  return ((unsigned) ((e - 1 + 15) << 10) + (unsigned) q - 1024) ;
}

// The self-test's HALF check, and more: every value Keep() can give comes back within half a unit in the last place
// (2^-11 of the value, or 2^-25 below the normal range), finite and never above the largest; every finite 16-bit float
// from 0 to 65504 converts back to itself; FromHalf agrees with the definition for every code but exponent 31; ToHalf
// gives the nearest code over the same 200,001 values.
TEST_GROUP (HdrHalfRoundTrip)
{
  int bad = 0 ;
  int notNearest = 0 ;
  double worst = 0 ;
  float firstNotNearest = 0 ;
  for (int i = 0 ; i <= 200000 ; i++)
  {
    float v = i == 200000 ? HdrPicture::MaxValue : (float) (1e-9 * pow (65504e9, i / 200000.0)) ;
    unsigned short h = HdrPicture::ToHalf (v) ;
    float back = HdrPicture::FromHalf (h) ;
    double error = fabs ((double) back - v) ;
    double allowed = v >= ldexp (1.0, -14) ? v * ldexp (1.0, -11) : ldexp (1.0, -25) ;
    if (error / (v > 6.103515625e-05 ? v : 6.103515625e-05) > worst)
      worst = error / (v > 6.103515625e-05 ? v : 6.103515625e-05) ;
    if (!std::isfinite (back) || back > HdrPicture::MaxValue || back < 0 || error > allowed * 1.0000001)
      bad++ ;
    if (h != EncodeHalf (v) && notNearest++ == 0)
      firstNotNearest = v ;
  }
  CHECK_CONTEXT ("200,001 values from 1e-9 to 65504, largest error %.3g of the value", worst) ;
  CHECK_EQ (bad, 0) ;
  CHECK (worst <= ldexp (1.0, -11) * 1.0000001) ;
  CHECK_CONTEXT ("ToHalf against the nearest code, the first value different %.9g", firstNotNearest) ;
  CHECK_EQ (notNearest, 0) ;

  int changed = 0 ;
  for (unsigned h = 0 ; h <= 0x7BFF ; h++)
    if (HdrPicture::ToHalf (HdrPicture::FromHalf ((unsigned short) h)) != h)
      changed++ ;
  CHECK_CONTEXT ("every 16-bit float from 0 to 65504 through FromHalf and ToHalf") ;
  CHECK_EQ (changed, 0) ;

  int wrong = 0 ;
  unsigned firstWrong = 0 ;
  for (unsigned h = 0 ; h <= 0xFFFF ; h++)
    if (((h >> 10) & 31) != 31 && (double) HdrPicture::FromHalf ((unsigned short) h) != DecodeHalf (h) && wrong++ == 0)
      firstWrong = h ;
  CHECK_CONTEXT ("FromHalf of every code but exponent 31 against the definition, the first wrong 0x%04X", firstWrong) ;
  CHECK_EQ (wrong, 0) ;
}

//------------------------------------------------------------------------------------------------------------------------
// Keep (pvhdr.h): every value kept is finite; a colour channel is 0 to MaxValue (negative values are 0), alpha 0 to 1
// (1 when the render has no alpha channel), and where alpha is 0 the colour is 0. The colour is not premultiplied. A
// NaN fails every comparison and becomes 0 (pvhdr.cpp). The pixels are the self-test's, with a few more.

struct KeepCase
{
  const char    *Name ;
  float         In [4] ;
  bool          UseAlpha ;
  float         Kept [4] ;
} ;

std::string Text (const float *p)
{
  char buffer [128] ;
  snprintf (buffer, sizeof (buffer), "%.9g %.9g %.9g %.9g", p [0], p [1], p [2], p [3]) ;
  return (buffer) ;
}

TEST_GROUP (HdrKeep)
{
  const KeepCase cases [] =
  {
    { "black",                { 0.0f, 0.0f, 0.0f, 1.0f },         true,  { 0.0f, 0.0f, 0.0f, 1.0f } },
    { "grey 0.18",            { 0.18f, 0.18f, 0.18f, 1.0f },      true,  { 0.18f, 0.18f, 0.18f, 1.0f } },
    { "grey 0.5",             { 0.5f, 0.5f, 0.5f, 1.0f },         true,  { 0.5f, 0.5f, 0.5f, 1.0f } },
    { "white",                { 1.0f, 1.0f, 1.0f, 1.0f },         true,  { 1.0f, 1.0f, 1.0f, 1.0f } },
    { "grey 1.25",            { 1.25f, 1.25f, 1.25f, 1.0f },      true,  { 1.25f, 1.25f, 1.25f, 1.0f } },
    { "grey 1.5",             { 1.5f, 1.5f, 1.5f, 1.0f },         true,  { 1.5f, 1.5f, 1.5f, 1.0f } },
    { "grey 2",               { 2.0f, 2.0f, 2.0f, 1.0f },         true,  { 2.0f, 2.0f, 2.0f, 1.0f } },
    { "grey 3",               { 3.0f, 3.0f, 3.0f, 1.0f },         true,  { 3.0f, 3.0f, 3.0f, 1.0f } },
    { "grey 4",               { 4.0f, 4.0f, 4.0f, 1.0f },         true,  { 4.0f, 4.0f, 4.0f, 1.0f } },
    { "grey 6",               { 6.0f, 6.0f, 6.0f, 1.0f },         true,  { 6.0f, 6.0f, 6.0f, 1.0f } },
    { "grey 8",               { 8.0f, 8.0f, 8.0f, 1.0f },         true,  { 8.0f, 8.0f, 8.0f, 1.0f } },
    { "grey 16",              { 16.0f, 16.0f, 16.0f, 1.0f },      true,  { 16.0f, 16.0f, 16.0f, 1.0f } },
    { "grey 100",             { 100.0f, 100.0f, 100.0f, 1.0f },   true,  { 100.0f, 100.0f, 100.0f, 1.0f } },
    { "orange 4,1,0.25",      { 4.0f, 1.0f, 0.25f, 1.0f },        true,  { 4.0f, 1.0f, 0.25f, 1.0f } },
    { "red 0.9,0.3,0.1",      { 0.9f, 0.3f, 0.1f, 1.0f },         true,  { 0.9f, 0.3f, 0.1f, 1.0f } },
    { "negative -2,0.5,0.5",  { -2.0f, 0.5f, 0.5f, 1.0f },        true,  { 0.0f, 0.5f, 0.5f, 1.0f } },
    { "grey 2 alpha 0.5",     { 2.0f, 2.0f, 2.0f, 0.5f },         true,  { 2.0f, 2.0f, 2.0f, 0.5f } },
    { "huge alpha 0",         { 1e30f, 1e30f, 1e30f, 0.0f },      true,  { 0.0f, 0.0f, 0.0f, 0.0f } },
    { "NaN color",            { NaN, NaN, NaN, 1.0f },            true,  { 0.0f, 0.0f, 0.0f, 1.0f } },
    { "+inf color",           { Inf, Inf, Inf, 1.0f },            true,  { 65504.0f, 65504.0f, 65504.0f, 1.0f } },
    { "-inf color",           { -Inf, 0.5f, 0.5f, 1.0f },         true,  { 0.0f, 0.5f, 0.5f, 1.0f } },
    { "NaN alpha",            { 0.5f, 0.5f, 0.5f, NaN },          true,  { 0.0f, 0.0f, 0.0f, 0.0f } },
    { "alpha 2",              { 0.5f, 0.5f, 0.5f, 2.0f },         true,  { 0.5f, 0.5f, 0.5f, 1.0f } },
    { "no alpha channel 0.3", { 0.5f, 0.5f, 0.5f, 0.3f },         false, { 0.5f, 0.5f, 0.5f, 1.0f } },
    { "white alpha 0.25",     { 1.0f, 1.0f, 1.0f, 0.25f },        true,  { 1.0f, 1.0f, 1.0f, 0.25f } },
    { "grey 4 alpha 0.25",    { 4.0f, 4.0f, 4.0f, 0.25f },        true,  { 4.0f, 4.0f, 4.0f, 0.25f } },
    { "NaN alpha 0",          { NaN, NaN, NaN, 0.0f },            true,  { 0.0f, 0.0f, 0.0f, 0.0f } },
    { "grey 0.5 alpha 0.5",   { 0.5f, 0.5f, 0.5f, 0.5f },         true,  { 0.5f, 0.5f, 0.5f, 0.5f } },
    // more than the self-test has
    { "70000, above the largest", { 70000.0f, 65504.0f, 65503.0f, 1.0f }, true, { 65504.0f, 65504.0f, 65503.0f, 1.0f } },
    { "negative alpha",       { 0.5f, 0.5f, 0.5f, -0.5f },        true,  { 0.0f, 0.0f, 0.0f, 0.0f } },
    { "no alpha channel, NaN alpha", { 0.5f, 2.0f, -1.0f, NaN },  false, { 0.5f, 2.0f, 0.0f, 1.0f } },
    { "-0 color",             { -0.0f, -0.0f, -0.0f, 1.0f },      true,  { 0.0f, 0.0f, 0.0f, 1.0f } },
  } ;
  int outOfRange = 0 ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    float kept [4] ;
    HdrPicture::Keep (cases [i].In, cases [i].UseAlpha, kept) ;
    CHECK_CONTEXT ("Keep of %s", cases [i].Name) ;
    CHECK_EQ (Text (kept), Text (cases [i].Kept)) ;
    for (int k = 0 ; k < 4 ; k++)
      if (!(std::isfinite (kept [k]) && kept [k] >= 0.0f && kept [k] <= (k == 3 ? 1.0f : HdrPicture::MaxValue)))
        outOfRange++ ;
  }
  // the self-test's KEEP check: every value kept finite and in range
  CHECK_CONTEXT ("Keep of all the pixels above: values not finite or out of range") ;
  CHECK_EQ (outOfRange, 0) ;
}

//------------------------------------------------------------------------------------------------------------------------
// The picture's bookkeeping (pvhdr.h): TakeChanged gives the rectangle changed since the last call (right and bottom
// exclusive) and false when nothing changed; a new or cleared picture is all changed, has no pixel (0: alpha 0), is not
// bright and is complete; Put and the others clip to the picture; a pixel is stored as the 16-bit floats of what Keep
// gives. The self-test's PICTURE check, one condition a check.

bool Rect (const RECT& r, LONG left, LONG top, LONG right, LONG bottom)
{
  return (r.left == left && r.top == top && r.right == right && r.bottom == bottom) ;
}

void ContextRect (const char *what, const RECT& r)
{
  CHECK_CONTEXT ("%s; the last rectangle taken %ld,%ld to %ld,%ld", what, r.left, r.top, r.right, r.bottom) ;
}

TEST_GROUP (HdrPictureChanged)
{
  HdrPicture p (8, 4) ;
  RECT r = { -1, -1, -1, -1 } ;
  float grey [4] = { 0.5f, 0.5f, 0.5f, 1.0f } ;
  float bright [4] = { 3.0f, 0.5f, 0.5f, 1.0f } ;
  float block [2 * 2 * 4] = { 0.1f, 0.1f, 0.1f, 1, 0.2f, 0.2f, 0.2f, 1, 0.3f, 0.3f, 0.3f, 1, 0.4f, 0.4f, 0.4f, 1 } ;

  CHECK_EQ (p.Width, 8u) ;
  CHECK_EQ (p.Height, 4u) ;
  ContextRect ("a new picture: all changed", r) ;
  CHECK (p.TakeChanged (&r) && Rect (r, 0, 0, 8, 4)) ;
  ContextRect ("taken: nothing more", r) ;
  CHECK (!p.TakeChanged (&r)) ;
  CHECK (!p.Bright () && p.Complete ()) ;
  int nonZero = 0 ;
  for (size_t i = 0 ; i < 8 * 4 * 4 ; i++)
    nonZero += p.Pixels () [i] != 0 ;
  CHECK_EQ (nonZero, 0) ;

  p.Put (3, 2, grey, true) ;
  ContextRect ("Put (3, 2)", r) ;
  CHECK (p.TakeChanged (&r) && Rect (r, 3, 2, 4, 3)) ;
  CHECK (!p.Bright ()) ;
  CHECK_EQ (p.Pixels () [(2 * 8 + 3) * 4], HdrPicture::ToHalf (0.5f)) ;
  CHECK_EQ (p.Pixels () [(2 * 8 + 3) * 4 + 3], HdrPicture::ToHalf (1.0f)) ;

  p.Put (8, 0, grey, true) ;
  p.Put (0, 4, grey, true) ;
  ContextRect ("Put outside the picture: nothing changed", r) ;
  CHECK (!p.TakeChanged (&r)) ;

  p.PutBlock (6, 1, 7, 2, block, true) ;
  p.PutRectangle (1, 0, 2, 0, grey, true) ;
  ContextRect ("PutBlock (6, 1, 7, 2) and PutRectangle (1, 0, 2, 0): the union", r) ;
  CHECK (p.TakeChanged (&r) && Rect (r, 1, 0, 8, 3)) ;
  CHECK_EQ (p.Pixels () [(1 * 8 + 6) * 4], HdrPicture::ToHalf (0.1f)) ;
  CHECK_EQ (p.Pixels () [(1 * 8 + 7) * 4], HdrPicture::ToHalf (0.2f)) ;
  CHECK_EQ (p.Pixels () [(2 * 8 + 6) * 4], HdrPicture::ToHalf (0.3f)) ;
  CHECK_EQ (p.Pixels () [(2 * 8 + 7) * 4], HdrPicture::ToHalf (0.4f)) ;
  CHECK_EQ (p.Pixels () [(0 * 8 + 2) * 4 + 1], HdrPicture::ToHalf (0.5f)) ;

  p.PutRectangle (0, 3, 20, 20, bright, true) ;
  ContextRect ("PutRectangle (0, 3, 20, 20) of a bright pixel: clipped", r) ;
  CHECK (p.Bright ()) ;
  CHECK (p.TakeChanged (&r) && Rect (r, 0, 3, 8, 4)) ;
  CHECK_EQ (p.Pixels () [(3 * 8 + 7) * 4], HdrPicture::ToHalf (3.0f)) ;

  p.PutRectangle (5, 1, 4, 2, grey, true) ;
  p.PutBlock (2, 2, 1, 2, block, true) ;
  ContextRect ("PutRectangle and PutBlock with the corners the wrong way round: nothing", r) ;
  CHECK (!p.TakeChanged (&r)) ;

  p.PutBlock (7, 3, 8, 4, block, true) ;
  ContextRect ("PutBlock (7, 3, 8, 4) half outside: clipped, the pixel inside the block's first", r) ;
  CHECK (p.TakeChanged (&r) && Rect (r, 7, 3, 8, 4)) ;
  CHECK_EQ (p.Pixels () [(3 * 8 + 7) * 4], HdrPicture::ToHalf (0.1f)) ;

  p.Clear () ;
  ContextRect ("Clear", r) ;
  CHECK (!p.Bright () && p.Complete ()) ;
  CHECK_EQ (p.Pixels () [(3 * 8 + 7) * 4], (unsigned short) 0) ;
  CHECK (p.TakeChanged (&r) && Rect (r, 0, 0, 8, 4)) ;
  p.SetIncomplete () ;
  CHECK (!p.Complete ()) ;
  p.Clear () ;
  CHECK (p.Complete ()) ;
}

// Bright (pvhdr.h: a pixel above white since Clear()); pvhdr.cpp: a pixel counts as brighter than white when what shows
// of it over a white background is above white by more than 0.01, that is alpha * (brightest channel - 1) > 0.01.
// PutFrame: whether a real-time render's frame is bright is the newest frame's.
TEST_GROUP (HdrPictureBright)
{
  static const struct { const char *Name ; float Pixel [4] ; bool Bright ; } cases [] =
  {
    { "white",                    { 1.0f, 1.0f, 1.0f, 1.0f },     false },
    { "1.005, within the margin", { 1.005f, 0.0f, 0.0f, 1.0f },   false },
    { "1.02 in green",            { 0.0f, 1.02f, 0.0f, 1.0f },    true },
    { "3 in blue",                { 0.2f, 0.2f, 3.0f, 1.0f },     true },
    { "4 at alpha 0.25",          { 4.0f, 4.0f, 4.0f, 0.25f },    true },
    { "1.5 at alpha 0.01",        { 1.5f, 1.5f, 1.5f, 0.01f },    false },
    { "100 at alpha 0",           { 100.0f, 100.0f, 100.0f, 0.0f }, false },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    HdrPicture p (2, 2) ;
    p.Put (1, 1, cases [i].Pixel, true) ;
    CHECK_CONTEXT ("Bright after Put of %s", cases [i].Name) ;
    CHECK_EQ (p.Bright (), cases [i].Bright) ;
  }

  HdrPicture p (2, 1) ;
  float brightFrame [2 * 4] = { 3.0f, 3.0f, 3.0f, 1.0f, 0.5f, 0.5f, 0.5f, 1.0f } ;
  float dullFrame [2 * 4] = { 0.7f, 0.7f, 0.7f, 1.0f, 0.5f, 0.5f, 0.5f, 1.0f } ;
  RECT r = { -1, -1, -1, -1 } ;
  p.TakeChanged (&r) ;
  p.PutFrame (brightFrame, true) ;
  ContextRect ("PutFrame of a bright frame", r) ;
  CHECK (p.Bright ()) ;
  CHECK (p.TakeChanged (&r) && Rect (r, 0, 0, 2, 1)) ;
  CHECK_EQ (p.Pixels () [4], HdrPicture::ToHalf (0.5f)) ;
  p.PutFrame (dullFrame, true) ;
  CHECK_CONTEXT ("PutFrame of a frame within white after a bright one") ;
  CHECK (!p.Bright ()) ;
  p.Put (0, 0, brightFrame, true) ;
  p.Put (0, 0, dullFrame, true) ;
  CHECK_CONTEXT ("Put of a bright pixel, then a dull one over it: bright since Clear()") ;
  CHECK (p.Bright ()) ;
}

//------------------------------------------------------------------------------------------------------------------------
// The sizes kept as floats (pvhdr.cpp): at most MaxSide (16384) pixels a side and MaxPixels pixels, 16384 x 16384 in the
// 64-bit build and 4096 x 4096 in the 32-bit one; nothing of 0 pixels. MaxValue is the largest 16-bit float, 65504.

TEST_GROUP (HdrFits)
{
  CHECK_EQ (HdrPicture::MaxValue, 65504.0f) ;
  CHECK_EQ (HdrPicture::MaxSide, 16384u) ;
  static const struct { unsigned W ; unsigned H ; bool Fits ; } common [] =
  {
    { 1, 1, true }, { 4096, 4096, true }, { 16384, 1, true }, { 1, 16384, true }, { 16385, 1, false }, { 1, 16385, false },
    { 0, 100, false }, { 100, 0, false }, { 0, 0, false }, { 4294967295u, 1, false },
  } ;
  for (size_t i = 0 ; i < sizeof (common) / sizeof (common [0]) ; i++)
  {
    CHECK_CONTEXT ("Fits (%u, %u)", common [i].W, common [i].H) ;
    CHECK_EQ (HdrPicture::Fits (common [i].W, common [i].H), common [i].Fits) ;
  }
#ifdef _WIN64
  CHECK_CONTEXT ("the 64-bit build") ;
  CHECK_EQ (HdrPicture::MaxPixels, 16384ull * 16384ull) ;
  CHECK (HdrPicture::Fits (16384, 16384)) ;
  CHECK (HdrPicture::Fits (7680, 4320)) ;
#else
  CHECK_CONTEXT ("the 32-bit build") ;
  CHECK_EQ (HdrPicture::MaxPixels, 4096ull * 4096ull) ;
  CHECK (!HdrPicture::Fits (16384, 16384)) ;
  CHECK (!HdrPicture::Fits (7680, 4320)) ;
  CHECK (!HdrPicture::Fits (4097, 4096)) ;
  CHECK (HdrPicture::Fits (16384, 1024)) ;
#endif
}

//------------------------------------------------------------------------------------------------------------------------
// RollOff (pvhdr.h, as the shader's Highlights() does it): m is the brightest channel in times white. Up to white, or
// with no limit (0 or less), it is m unchanged. Above white it is 1 + room * tanh ((m - 1) / room), room = limit - 1,
// the argument of tanh capped at 10: value 1 and slope 1 at white, rising towards limit and never reaching it (tanh (10)
// is below 1), never above m. A limit of 1 or less leaves no room: white.

const double Limits [] = { 1.25, 1.5, 2.0, 4.0, 7.4, 8.0 } ;
const int LimitCount = sizeof (Limits) / sizeof (Limits [0]) ;

TEST_GROUP (HdrRollOffWhite)
{
  static const double below [] = { -1.0, 0.0, 0.25, 0.5, 0.999, 1.0 } ;
  for (int l = 0 ; l < LimitCount ; l++)
  {
    int changed = 0 ;
    double first = 0 ;
    for (size_t i = 0 ; i < sizeof (below) / sizeof (below [0]) ; i++)
      if (RollOff (below [i], Limits [l]) != below [i] && changed++ == 0)
        first = below [i] ;
    CHECK_CONTEXT ("RollOff at or below white (-1, 0, 0.25, 0.5, 0.999, 1), limit %g: the first changed %g", Limits [l], first) ;
    CHECK_EQ (changed, 0) ;
    CHECK_CONTEXT ("RollOff at white, limit %g: slope 1 just above white", Limits [l]) ;
    CHECK_NEAR ((RollOff (1.0 + 1e-6, Limits [l]) - 1.0) / 1e-6, 1.0, 1e-4) ;
  }
  static const double noLimit [] = { 0.0, -1.0 } ;
  static const double values [] = { 0.5, 1.0, 2.0, 100.0 } ;
  for (int l = 0 ; l < 2 ; l++)
    for (int i = 0 ; i < 4 ; i++)
    {
      CHECK_CONTEXT ("RollOff (%g, %g): no limit", values [i], noLimit [l]) ;
      CHECK_EQ (RollOff (values [i], noLimit [l]), values [i]) ;
    }
  static const double noRoom [] = { 1.0, 0.5 } ;
  for (int l = 0 ; l < 2 ; l++)
  {
    CHECK_CONTEXT ("RollOff above white with limit %g: no room, white", noRoom [l]) ;
    CHECK_EQ (RollOff (2.0, noRoom [l]), 1.0) ;
    CHECK_EQ (RollOff (0.5, noRoom [l]), 0.5) ;
  }
  // values of the formula, tanh (1) = 0.7615941559557649
  CHECK_CONTEXT ("RollOff (4, 4): 1 + 3 tanh (1)") ;
  CHECK_NEAR (RollOff (4.0, 4.0), 1.0 + 3.0 * 0.7615941559557649, 1e-12) ;
  CHECK_CONTEXT ("RollOff (2, 2): 1 + tanh (1)") ;
  CHECK_NEAR (RollOff (2.0, 2.0), 1.0 + 0.7615941559557649, 1e-12) ;
}

TEST_GROUP (HdrRollOffShape)
{
  for (int l = 0 ; l < LimitCount ; l++)
  {
    double limit = Limits [l] ;
    double last = -1 ;
    int falls = 0 ;
    int atOrAbove = 0 ;
    int aboveM = 0 ;
    for (int i = 0 ; i <= 200000 ; i++)
    {
      double m = i * 0.0005 ;                       // 0 to 100 times white
      double v = RollOff (m, limit) ;
      if (v < last)
        falls++ ;
      if (!(v < limit) && m < limit)
        atOrAbove++ ;
      if (m > 1 && !(v < limit))
        atOrAbove++ ;
      if (v > m)
        aboveM++ ;
      last = v ;
    }
    CHECK_CONTEXT ("RollOff over 0 to 100 times white, limit %g", limit) ;
    CHECK_EQ (falls, 0) ;
    CHECK_EQ (atOrAbove, 0) ;
    CHECK_EQ (aboveM, 0) ;
    // approaching the limit: within 1e-7 of the room far above white, still below it
    double room = limit - 1 ;
    CHECK_CONTEXT ("RollOff (1e6, %g): close below the limit", limit) ;
    CHECK (RollOff (1e6, limit) < limit) ;
    CHECK_NEAR (RollOff (1e6, limit), limit, 1e-7 * room) ;
    CHECK (RollOff (1e30, limit) < limit) ;
    // strictly rising above white while the curve still bends (half the room in)
    CHECK (RollOff (1.0 + 0.5 * room, limit) > RollOff (1.0 + 0.49 * room, limit)) ;
  }
}

}
