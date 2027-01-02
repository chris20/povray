//******************************************************************************
///
/// @file tests/windows/test_picture.cpp
///
/// Tests of windows/pvpicture.cpp: the size a picture file claims, whether it is
/// opened, exposure, and the pixels as they are kept and shown.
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

#include "pvpicture.h"
#include "pvhdr.h"

#include <climits>
#include <limits>
#include <sstream>

#include "check.h"

using namespace povwin ;

// The file formats as their makers describe them: OpenEXR (openexr.com, "OpenEXR File Layout": magic number, version, then
// attributes of a name, a type, a size and the data, ended by an empty name; the data window is a box of four 32-bit
// integers, its corners included) and Radiance HDR (radsite.lbl.gov, "File Formats": lines of text, an empty line, the
// resolution string such as "-Y 480 +X 640"), PNG (w3.org, "PNG Specification": a signature of eight bytes, then chunks of
// a length, a type, the data and a checksum, the first of them IHDR with 13 bytes; numbers begin with the highest byte).

namespace
{

std::string Int (int v)
{
  std::string s ;
  for (int i = 0 ; i < 4 ; i++)
    s += (char) (((unsigned) v >> (8 * i)) & 0xff) ;
  return (s) ;
}

std::string Text (const char *s)
{
  return (std::string (s) + '\0') ;
}

std::string Attribute (const char *name, const char *type, const std::string& data)
{
  return (Text (name) + Text (type) + Int ((int) data.size ()) + data) ;
}

std::string Box (int x1, int y1, int x2, int y2)
{
  return (Int (x1) + Int (y1) + Int (x2) + Int (y2)) ;
}

const std::string ExrStart ("\x76\x2f\x31\x01\x02\0\0\0", 8) ;

bool Read (const std::string& bytes, PictureHeader *h)
{
  std::istringstream in (bytes) ;
  h->Kind = (PictureKind) 99 ;
  h->Width = h->Height = 12345 ;
  return (ReadPictureHeader (in, h)) ;
}

unsigned char ByteFor (double value, double factor)
{
  std::vector<unsigned char> table ;
  ExposureTable (factor, &table) ;
  return (table.size () == 65536 ? table [HdrPicture::ToHalf ((float) value)] : (unsigned char) 77) ;
}

}

TEST_GROUP (PictureHeaderExr)
{
  PictureHeader h ;

  if (CHECK (Read (ExrStart + Attribute ("dataWindow", "box2i", Box (0, 0, 639, 479)) + Text (""), &h)))
  {
    CHECK_EQ ((int) h.Kind, (int) pkOpenExr) ;
    CHECK_EQ (h.Width, 640ull) ;
    CHECK_EQ (h.Height, 480ull) ;
  }
  // the data window is not the first attribute, and does not start at 0,0
  if (CHECK (Read (ExrStart + Attribute ("comments", "string", std::string (70000, 'x')) + Attribute ("compression", "compression", std::string (1, '\3')) +
                   Attribute ("dataWindow", "box2i", Box (-10, -20, 89, 59)) + Attribute ("displayWindow", "box2i", Box (0, 0, 9, 9)) + Text (""), &h)))
  {
    CHECK_EQ (h.Width, 100ull) ;
    CHECK_EQ (h.Height, 80ull) ;
  }
  // the largest box there is: no overflow
  if (CHECK (Read (ExrStart + Attribute ("dataWindow", "box2i", Box (INT_MIN, INT_MIN, INT_MAX, INT_MAX)), &h)))
  {
    CHECK_EQ (h.Width, 4294967296ull) ;
    CHECK_EQ (h.Height, 4294967296ull) ;
  }
}

TEST_GROUP (PictureHeaderExrDamaged)
{
  PictureHeader h ;
  const std::string whole = ExrStart + Attribute ("channels", "chlist", std::string (40, 'c')) + Attribute ("dataWindow", "box2i", Box (0, 0, 639, 479)) ;

  for (size_t n = 4 ; n < whole.size () ; n++)
  {
    CHECK_CONTEXT ("cut after %u bytes", (unsigned) n) ;
    CHECK (!Read (whole.substr (0, n), &h)) ;
  }
  CHECK_CONTEXT ("no data window") ;
  CHECK (!Read (ExrStart + Attribute ("channels", "chlist", "abc") + Text (""), &h)) ;
  CHECK_CONTEXT ("another type") ;
  CHECK (!Read (ExrStart + Attribute ("dataWindow", "box2f", Box (0, 0, 9, 9)) + Text (""), &h)) ;
  CHECK_CONTEXT ("a negative size") ;
  CHECK (!Read (ExrStart + Text ("channels") + Text ("chlist") + Int (-5) + Attribute ("dataWindow", "box2i", Box (0, 0, 9, 9)), &h)) ;
  CHECK_CONTEXT ("the corners the wrong way round") ;
  CHECK (!Read (ExrStart + Attribute ("dataWindow", "box2i", Box (9, 9, 0, 0)) + Text (""), &h)) ;
  CHECK_CONTEXT ("a name without an end") ;
  CHECK (!Read (ExrStart + std::string (100000, 'n'), &h)) ;
}

TEST_GROUP (PictureHeaderRadiance)
{
  PictureHeader h ;

  if (CHECK (Read ("#?RADIANCE\n# made by hand\nFORMAT=32-bit_rle_rgbe\nEXPOSURE=0.5\n\n-Y 480 +X 640\n\2\2", &h)))
  {
    CHECK_EQ ((int) h.Kind, (int) pkRadiance) ;
    CHECK_EQ (h.Width, 640ull) ;
    CHECK_EQ (h.Height, 480ull) ;
    CHECK (!h.ByColumns) ;
  }
  // stored by columns
  if (CHECK (Read ("#?RGBE\nFORMAT=32-bit_rle_rgbe\n\n+X 640 -Y 480\n", &h)))
  {
    CHECK_EQ (h.Width, 640ull) ;
    CHECK_EQ (h.Height, 480ull) ;
    CHECK (h.ByColumns) ;
  }
  CHECK_CONTEXT ("larger than any number of the reader's") ;
  if (Read ("#?RADIANCE\n\n-Y 99999999999 +X 5\n", &h))
    CHECK_EQ (h.Height, 99999999999ull) ;
  CHECK_CONTEXT ("no resolution") ;
  CHECK (!Read ("#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n", &h)) ;
  CHECK_CONTEXT ("two heights") ;
  CHECK (!Read ("#?RADIANCE\n\n-Y 480 +Y 640\n", &h)) ;
  CHECK_CONTEXT ("one number") ;
  CHECK (!Read ("#?RADIANCE\n\n-Y 480\n", &h)) ;
  CHECK_CONTEXT ("a line without an end") ;
  CHECK (!Read ("#?RADIANCE\n" + std::string (5000000, 'x'), &h)) ;
}

// The size line is the one that the file's reader (hdr.cpp) takes: it reads the lines from the start of the file on, each ends with a line
// feed or a carriage return, one of more than 2047 characters goes on as the next, and the first that begins with a sign has the size.
TEST_GROUP (PictureHeaderRadianceLines)
{
  struct Case { const char *What ; std::string Bytes ; unsigned long long Width ; unsigned long long Height ; } ;
  const std::string small ("\n\n-Y 10 +X 12\n") ;
  const Case cases [] =
  {
    { "lines that end with CR LF", "#?RADIANCE\r\nFORMAT=32-bit_rle_rgbe\r\n\r\n-Y 480 +X 640\r\n", 640, 480 },
    { "with CR alone", "#?RADIANCE\rFORMAT=32-bit_rle_rgbe\r\r-Y 480 +X 640\r", 640, 480 },
    { "with LF CR", "#?RADIANCE\n\rFORMAT=32-bit_rle_rgbe\n\r\n\r-Y 480 +X 640\n\r", 640, 480 },
    { "the end of the file behind the size", "#?RADIANCE\n\n-Y 480 +X 640", 640, 480 },
    { "a size behind a CR, with another one behind the next LF", "#?RADIANCE\nVIEW=\r-Y 20000 +X 30000" + small, 30000, 20000 },
    { "a size in the second line of a file with a short first one", "#?\n-Y 20000 +X 30000" + small, 30000, 20000 },
    { "the same with CR", "#?\r-Y 20000 +X 30000" + small, 30000, 20000 },
    { "a size where the reader takes the rest of a long line as the next", "#?RADIANCE\nVIEW=" + std::string (2042, 'x') + "-Y 20000 +X 30000" + small, 30000, 20000 },
    { "one character before that", "#?RADIANCE\nVIEW=" + std::string (2041, 'x') + "-Y 20000 +X 30000" + small, 12, 10 },
    { "one behind it", "#?RADIANCE\nVIEW=" + std::string (2043, 'x') + "-Y 20000 +X 30000" + small, 12, 10 },
    { "in the first line", "#?" + std::string (2045, 'x') + "-Y 20000 +X 30000" + small, 30000, 20000 },
    { "in the third part of a line", "#?RADIANCE\n" + std::string (2 * 2047, 'x') + "-Y 20000 +X 30000" + small, 30000, 20000 },
    { "a zero byte in front of it", std::string ("#?RADIANCE\n\0-Y 20000 +X 30000", 30) + small, 12, 10 },
  } ;

  for (const Case& c : cases)
  {
    PictureHeader h ;
    CHECK_CONTEXT ("%s", c.What) ;
    if (CHECK (Read (c.Bytes, &h)))
    {
      CHECK_EQ ((int) h.Kind, (int) pkRadiance) ;
      CHECK_EQ (h.Width, c.Width) ;
      CHECK_EQ (h.Height, c.Height) ;
    }
  }
}

TEST_GROUP (PictureHeaderPng)
{
  PictureHeader h ;
  const std::string start ("\x89PNG\r\n\x1a\n", 8) ;
  const std::string rest ("\x08\x02\0\0\0\x12\x34\x56\x78", 9) ;
  const std::string whole = start + std::string ("\0\0\0\x0dIHDR\0\0\x02\x80\0\0\x01\xe0", 16) + rest ;

  if (CHECK (Read (whole, &h)))
  {
    CHECK_EQ ((int) h.Kind, (int) pkPng) ;
    CHECK_EQ (h.Width, 640ull) ;
    CHECK_EQ (h.Height, 480ull) ;
  }
  // the gray ones of up to 8 bits: bits for each channel, kind of color (0 gray, 2 color, 3 with a palette, 4 gray and 6 color with alpha)
  for (int bits : { 1, 2, 4, 8, 16 })
    for (int color : { 0, 2, 3, 4, 6 })
    {
      CHECK_CONTEXT ("%d bits, color %d", bits, color) ;
      if (CHECK (Read (start + std::string ("\0\0\0\x0dIHDR\0\0\x02\x80\0\0\x01\xe0", 16) + (char) bits + (char) color + rest.substr (2), &h)))
        CHECK_EQ (h.Gray8, bits <= 8 && color == 0) ;
    }
  CHECK_CONTEXT ("the largest number there is") ;
  if (CHECK (Read (start + std::string ("\0\0\0\x0dIHDR\xff\xff\xff\xff\x80\0\0\0", 16) + rest, &h)))
  {
    CHECK_EQ (h.Width, 4294967295ull) ;
    CHECK_EQ (h.Height, 2147483648ull) ;
  }
  for (size_t n = 8 ; n < 26 ; n++)
  {
    CHECK_CONTEXT ("cut after %u bytes", (unsigned) n) ;
    CHECK (!Read (whole.substr (0, n), &h)) ;
    CHECK_EQ ((int) h.Kind, (int) pkPng) ;
  }
  CHECK_CONTEXT ("another chunk first") ;
  CHECK (!Read (start + std::string ("\0\0\0\x0dIDAT\0\0\x02\x80\0\0\x01\xe0", 16) + rest, &h)) ;
  CHECK_CONTEXT ("a wrong length") ;
  CHECK (!Read (start + std::string ("\0\0\0\x0cIHDR\0\0\x02\x80\0\0\x01\xe0", 16) + rest, &h)) ;
}

TEST_GROUP (PictureHeaderOther)
{
  PictureHeader h ;

  CHECK (!Read ("", &h)) ;
  CHECK_EQ ((int) h.Kind, (int) pkUnknown) ;
  CHECK (!Read ("GIF89a\x10\0\x10\0", &h)) ;
  CHECK_EQ ((int) h.Kind, (int) pkUnknown) ;
  CHECK (!Read ("\x89PNG\n\n\x1a\n", &h)) ;                               // damaged on the way by a change of line ends
  CHECK_EQ ((int) h.Kind, (int) pkUnknown) ;
  CHECK (!Read ("camera { location <0, 1, -4> }\n-Y 480 +X 640\n", &h)) ;
  CHECK_EQ ((int) h.Kind, (int) pkUnknown) ;
}

TEST_GROUP (PictureChecked)
{
  const unsigned long long GB = 1ull << 30 ;
  PictureHeader exr = { pkOpenExr, 1920, 1080 } ;
  PictureHeader hdr = { pkRadiance, 1920, 1080 } ;

  CHECK_EQ ((int) CheckPicture (exr, 500, 8 * GB), (int) ppNone) ;          // one colour compresses to nearly nothing
  CHECK_EQ ((int) CheckPicture (hdr, 1920 * 1080 * 4, 8 * GB), (int) ppNone) ;
  exr.Width = 0 ;
  CHECK_EQ ((int) CheckPicture (exr, 5000, 8 * GB), (int) ppNoPixels) ;
  // no side longer than the HDR display can show
  exr.Width = 16384 ;
  exr.Height = 1 ;
  CHECK_EQ ((int) CheckPicture (exr, 5000, 8 * GB), (int) ppNone) ;
  exr.Width = 16385 ;
  CHECK_EQ ((int) CheckPicture (exr, 5000, 8 * GB), (int) ppTooLarge) ;
  exr.Width = exr.Height = 4294967296ull ;                                  // width times height is 0 in 64 bits
  CHECK_EQ ((int) CheckPicture (exr, 5000, 8 * GB), (int) ppTooLarge) ;
  // 16384 x 16384 are 268 million pixels: the reader takes 28 bytes for each, 7.5 GB
  exr.Width = exr.Height = 16384 ;
  if (sizeof (void *) == 4)
  {
    // a 32-bit program cannot have that much, however much is free
    CHECK_EQ ((int) CheckPicture (exr, 5000, 100 * GB), (int) ppTooLarge) ;
    return ;
  }
  CHECK_EQ ((int) CheckPicture (exr, 5000, 100 * GB), (int) ppNone) ;
  CHECK_EQ ((int) CheckPicture (exr, 5000, 7 * GB), (int) ppTooLittleMemory) ;
  // the file is in memory too while it is read
  CHECK_EQ ((int) CheckPicture (exr, 5000, 8 * GB), (int) ppNone) ;
  CHECK_EQ ((int) CheckPicture (exr, 1 * GB, 8 * GB), (int) ppTooLittleMemory) ;
  // a Radiance file has at least four bytes for each line
  hdr.Height = 10000 ;
  CHECK_EQ ((int) CheckPicture (hdr, 39999, 100 * GB), (int) ppCutShort) ;
  CHECK_EQ ((int) CheckPicture (hdr, 40100, 100 * GB), (int) ppNone) ;
  // one that is stored by columns has a line for each of them: 10 x 5000 pixels of one color need not have more than a few bytes
  const PictureHeader narrow = { pkRadiance, 10, 5000, true } ;
  const PictureHeader wide = { pkRadiance, 5000, 10, true } ;
  CHECK_EQ ((int) CheckPicture (narrow, 100, 8 * GB), (int) ppNone) ;
  CHECK_EQ ((int) CheckPicture (narrow, 39, 8 * GB), (int) ppCutShort) ;
  CHECK_EQ ((int) CheckPicture (wide, 19999, 8 * GB), (int) ppCutShort) ;
  CHECK_EQ ((int) CheckPicture (wide, 20100, 8 * GB), (int) ppNone) ;
}

TEST_GROUP (PictureExposure)
{
  CHECK_NEAR (ExposureFactor (0), 1.0, 1e-12) ;
  CHECK_NEAR (ExposureFactor (2), 2.0, 1e-12) ;
  CHECK_NEAR (ExposureFactor (-4), 0.25, 1e-12) ;
  CHECK_NEAR (ExposureFactor (1), 1.4142135623730951, 1e-12) ;
  CHECK_EQ (NextExposure (0, 1), 1) ;
  CHECK_EQ (NextExposure (0, -1), -1) ;
  CHECK_EQ (NextExposure (24, 1), 24) ;
  CHECK_EQ (NextExposure (-24, -1), -24) ;
  CHECK_EQ (NextExposure (23, 5), 24) ;
}

TEST_GROUP (PictureKeys)
{
  CHECK_EQ (ExposureKey ('B', false), 1) ;
  CHECK_EQ (ExposureKey ('B', true), 1) ;
  CHECK_EQ (ExposureKey ('D', false), -1) ;
  CHECK_EQ (ExposureKey ('D', true), -1) ;
  CHECK_EQ (ExposureKey ('E', false), 1) ;
  CHECK_EQ (ExposureKey ('E', true), -1) ;
  // no other key has a meaning (the codes of the letters are those of the capitals: 'b' is a key of the number pad)
  for (unsigned key = 0 ; key < 256 ; key++)
  {
    if (key == 'B' || key == 'D' || key == 'E')
      continue ;
    CHECK_CONTEXT ("key %u", key) ;
    CHECK_EQ (ExposureKey (key, false), 0) ;
    CHECK_EQ (ExposureKey (key, true), 0) ;
  }
}

TEST_GROUP (PictureBytes)
{
  CHECK_EQ ((int) ByteFor (0.0, 1.0), 0) ;
  CHECK_EQ ((int) ByteFor (1.0, 1.0), 255) ;
  CHECK_EQ ((int) ByteFor (7.0, 1.0), 255) ;
  CHECK_EQ ((int) ByteFor (0.5, 2.0), 255) ;
  CHECK_EQ ((int) ByteFor (4.0, 0.25), 255) ;
  CHECK_EQ ((int) ByteFor (0.2140, 1.0), 127) ;                             // sRGB: 0.21404 is 0.5
  CHECK_EQ ((int) ByteFor (0.856, 0.25), 127) ;
  CHECK_EQ ((int) ByteFor (0.0025, 1.0), 8) ;                               // on the straight part: 0.0025 x 12.92 x 255 = 8.2

  std::vector<unsigned char> table ;
  ExposureTable (1.0, &table) ;
  if (!CHECK_EQ (table.size (), (size_t) 65536))
    return ;
  int down = 0 ;
  for (unsigned h = 1 ; h <= 0x7bff ; h++)
    down += table [h] < table [h - 1] ;
  CHECK_EQ (down, 0) ;                                                      // brighter never gets darker
  CHECK_EQ ((int) table [0x7c00], 255) ;                                    // infinity
  CHECK_EQ ((int) table [0x7e00], 0) ;                                      // not a number
  CHECK_EQ ((int) table [0xbc00], 0) ;                                      // -1
}

TEST_GROUP (PicturePixels)
{
  PictureStore p (20, 9) ;
  float v [4] ;
  float row [20 * 4] ;
  unsigned char bytes [20 * 3 + 1] ;
  std::vector<unsigned char> table ;

  ExposureTable (1.0, &table) ;
  CHECK (!p.HasAlpha ()) ;
  p.Put (3, 2, 0.5f, 1.0f, 40.0f, 1.0f, false) ;
  p.Get (3, 2, v) ;
  CHECK_NEAR (v [0], 0.5, 1e-6) ;
  CHECK_NEAR (v [1], 1.0, 1e-6) ;
  CHECK_NEAR (v [2], 40.0, 1e-3) ;
  CHECK_NEAR (v [3], 1.0, 1e-6) ;
  CHECK (!p.HasAlpha ()) ;
  p.FloatRow (2, 0.5, row) ;
  CHECK_NEAR (row [12], 0.25, 1e-6) ;
  CHECK_NEAR (row [14], 20.0, 1e-3) ;
  CHECK_NEAR (row [15], 1.0, 1e-6) ;                                        // the exposure is not for alpha
  memset (bytes, 0x55, sizeof (bytes)) ;
  p.ByteRow (2, table, bytes) ;
  CHECK_EQ ((int) bytes [9], 255) ;                                         // blue, green, red
  CHECK_EQ ((int) bytes [10], 255) ;
  CHECK_EQ ((int) bytes [11], 188) ;                                        // sRGB: 0.5 is 0.7354
  CHECK_EQ ((int) bytes [60], 0x55) ;                                       // nothing written after the row

  // premultiplied, as OpenEXR files are: the colour is divided by alpha
  p.Put (4, 2, 0.25f, 0.5f, 1.0f, 0.5f, true) ;
  p.Get (4, 2, v) ;
  CHECK_NEAR (v [0], 0.5, 1e-6) ;
  CHECK_NEAR (v [1], 1.0, 1e-6) ;
  CHECK_NEAR (v [2], 2.0, 1e-6) ;
  CHECK_NEAR (v [3], 0.5, 1e-3) ;
  CHECK (p.HasAlpha ()) ;
  // nothing there: the checks of the render window show, light and dark by turns every eight pixels
  p.Put (0, 0, 0.0f, 0.0f, 0.0f, 0.0f, true) ;
  p.Put (8, 0, 0.0f, 0.0f, 0.0f, 0.0f, true) ;
  p.Put (8, 8, 0.0f, 0.0f, 0.0f, 0.0f, true) ;
  p.ByteRow (0, table, bytes) ;
  CHECK_EQ ((int) bytes [0], 0xff) ;
  CHECK_EQ ((int) bytes [8 * 3], 0xc0) ;
  p.ByteRow (8, table, bytes) ;
  CHECK_EQ ((int) bytes [8 * 3], 0xff) ;

  // what a damaged file can hold
  const float nan = std::numeric_limits<float>::quiet_NaN () ;
  const float inf = std::numeric_limits<float>::infinity () ;
  p.Put (5, 5, nan, -3.0f, inf, nan, false) ;
  p.Get (5, 5, v) ;
  for (int i = 0 ; i < 4 ; i++)
  {
    CHECK_CONTEXT ("value %d", i) ;
    CHECK (v [i] >= 0.0f && v [i] <= HdrPicture::MaxValue) ;
  }
  p.Put (20, 0, 1.0f, 1.0f, 1.0f, 1.0f, false) ;                            // outside: nothing happens
  p.Put (0, 9, 1.0f, 1.0f, 1.0f, 1.0f, false) ;
  p.Get (0, 1, v) ;
  CHECK_NEAR (v [0], 0.0, 1e-9) ;
}

TEST_GROUP (PictureTitles)
{
  CHECK (PictureTitle (L"night.exr", 1920, 1080, 1.0, 0) == L"night.exr (1920 x 1080) 100%") ;
  CHECK (PictureTitle (L"night.exr", 1920, 1080, 0.5, 3) == L"night.exr (1920 x 1080) 50%, exposure +1.5") ;
  CHECK (PictureTitle (L"night.exr", 1920, 1080, 2.0 / 3, -2) == L"night.exr (1920 x 1080) 67%, exposure -1") ;
  const float v [4] = { 0.125f, 1.0f, 40.0f, 0.5f } ;
  CHECK (PixelTitle (12, 7, v, false) == L"12, 7: 0.125 1 40") ;
  CHECK (PixelTitle (12, 7, v, true) == L"12, 7: 0.125 1 40, alpha 0.5") ;
  // no more digits than a 16-bit float has: 2.2 is kept as 2.19922
  const float w [4] = { 2.19922f, 0.79980f, 1234.0f, 1.0f } ;
  CHECK (PixelTitle (0, 0, w, false) == L"0, 0: 2.2 0.8 1234") ;
}
