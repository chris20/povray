//******************************************************************************
///
/// @file windows/pvpicture.cpp
///
/// A picture file shown in the render window: what needs no window (see
/// pvpicture.h). Its window is in pvpicturewin.cpp.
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

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>

namespace povwin
{

// ---- the file's header ------------------------------------------------------------------------------------------------

// a text ended by a zero byte, of at most Limit characters; false at the end of the file or when it is longer
static bool ReadName (std::istream& file, size_t Limit, std::string *name)
{
  name->clear () ;
  for (int c = file.get () ; c != EOF ; c = file.get ())
  {
    if (c == 0)
      return (true) ;
    if (name->size () >= Limit)
      return (false) ;
    *name += (char) c ;
  }
  return (false) ;
}

static bool ReadInt (std::istream& file, int *value)
{
  unsigned char b [4] ;

  if (!file.read ((char *) b, 4))
    return (false) ;
  *value = (int) (b [0] | (unsigned) b [1] << 8 | (unsigned) b [2] << 16 | (unsigned) b [3] << 24) ;
  return (true) ;
}

// OpenEXR, after the magic number: a version, then attributes until an empty name. The size is that of the data window.
static bool ReadExrHeader (std::istream& file, PictureHeader *header)
{
  std::string           name ;
  std::string           type ;
  int                   version ;
  int                   size ;
  int                   box [4] ;

  if (!ReadInt (file, &version))
    return (false) ;
  while (ReadName (file, 255, &name) && !name.empty ())
  {
    if (!ReadName (file, 255, &type) || !ReadInt (file, &size) || size < 0)
      return (false) ;
    if (name != "dataWindow")
    {
      // read, not only skipped: a position past the end of a file is no error by itself
      if (!file.ignore (size) || file.gcount () != size)
        return (false) ;
      continue ;
    }
    if (type != "box2i" || size != 16)
      return (false) ;
    for (int i = 0 ; i < 4 ; i++)
      if (!ReadInt (file, &box [i]))
        return (false) ;
    if (box [2] < box [0] || box [3] < box [1])
      return (false) ;
    header->Width = (unsigned long long) ((long long) box [2] - box [0] + 1) ;
    header->Height = (unsigned long long) ((long long) box [3] - box [1] + 1) ;
    return (true) ;
  }
  return (false) ;
}

// Radiance HDR, after its first line: lines of text up to the resolution string, such as "-Y 480 +X 640"
static bool ReadRadianceHeader (std::istream& file, PictureHeader *header)
{
  char                  line [2048] ;
  char                  axis1 [3] ;
  char                  axis2 [3] ;
  unsigned long long    size1 ;
  unsigned long long    size2 ;

  // (a line longer than this fails, as does the end of the file; real headers have a few dozen lines at most)
  for (int i = 0 ; i < 10000 && file.getline (line, sizeof (line)) ; i++)
  {
    if (line [0] != '-' && line [0] != '+')
      continue ;
    if (sscanf (line, "%2[+-XY] %llu %2[+-XY] %llu", axis1, &size1, axis2, &size2) != 4)
      return (false) ;
    if (axis1 [1] == 'Y' && axis2 [1] == 'X')
    {
      header->Width = size2 ;
      header->Height = size1 ;
      return (true) ;
    }
    if (axis1 [1] == 'X' && axis2 [1] == 'Y')
    {
      header->Width = size1 ;
      header->Height = size2 ;
      return (true) ;
    }
    return (false) ;
  }
  return (false) ;
}

// PNG, after the first four bytes: the rest of the signature, then the chunk IHDR, which begins with the size
static bool ReadPngHeader (std::istream& file, PictureHeader *header)
{
  unsigned char         b [20] ;

  if (!file.read ((char *) b, sizeof (b)))
    return (false) ;
  if (memcmp (b + 4, "\0\0\0\x0dIHDR", 8) != 0)
    return (false) ;
  header->Width = (unsigned long long) b [12] << 24 | b [13] << 16 | b [14] << 8 | b [15] ;
  header->Height = (unsigned long long) b [16] << 24 | b [17] << 16 | b [18] << 8 | b [19] ;
  return (true) ;
}

bool ReadPictureHeader (std::istream& file, PictureHeader *header)
{
  char                  start [4] = { 0, 0, 0, 0 } ;
  char                  line [2048] ;

  header->Kind = pkUnknown ;
  header->Width = header->Height = 0 ;
  if (!file.read (start, 4))
    return (false) ;
  if (memcmp (start, "\x76\x2f\x31\x01", 4) == 0)
  {
    header->Kind = pkOpenExr ;
    return (ReadExrHeader (file, header)) ;
  }
  if (memcmp (start, "\x89PNG", 4) == 0)
  {
    if (file.get () != '\r' || file.get () != '\n' || file.get () != 0x1a || file.get () != '\n')
      return (false) ;
    file.seekg (-4, std::ios::cur) ;
    header->Kind = pkPng ;
    return (ReadPngHeader (file, header)) ;
  }
  if (start [0] == '#' && start [1] == '?')
  {
    header->Kind = pkRadiance ;
    return (file.getline (line, sizeof (line)) && ReadRadianceHeader (file, header)) ;
  }
  return (false) ;
}

PictureProblem CheckPicture (const PictureHeader& header, unsigned long long FileBytes, unsigned long long FreeBytes)
{
  // What a file's reader takes at the most for each pixel while it reads: the OpenEXR reader the pixels as 16-bit floats
  // (8 bytes) beside the image of five 32-bit floats it makes of them (20 bytes)
  const unsigned long long BytesPerPixel = 28 ;
  // what has to stay free for everything else
  const unsigned long long Reserve = 512ull << 20 ;

  if (header.Width == 0 || header.Height == 0)
    return (ppNoPixels) ;
  // (the sides first: the product of two larger ones might not fit)
  if (header.Width > HdrPicture::MaxSide || header.Height > HdrPicture::MaxSide || header.Width * header.Height > HdrPicture::MaxPixels)
    return (ppTooLarge) ;
  // a Radiance file has four bytes for each line at the least, however well it is compressed
  if (header.Kind == pkRadiance && FileBytes < header.Height * 4)
    return (ppCutShort) ;
  // (the file itself is read into memory first)
  if (header.Width * header.Height * BytesPerPixel + FileBytes + Reserve > FreeBytes)
    return (ppTooLittleMemory) ;
  return (ppNone) ;
}

// ---- exposure and zoom ------------------------------------------------------------------------------------------------

double ExposureFactor (int HalfStops)
{
  return (pow (2.0, HalfStops / 2.0)) ;
}

int NextExposure (int HalfStops, int Steps)
{
  return (std::max (-ExposureLimit, std::min (ExposureLimit, HalfStops + Steps))) ;
}

int ExposureKey (unsigned Key, bool Shift)
{
  switch (Key)
  {
    case 'B' :
         return (1) ;

    case 'D' :
         return (-1) ;

    case 'E' :
         return (Shift ? -1 : 1) ;
  }
  return (0) ;
}

static const double     ZoomSteps [] =
{
  1.0 / 16, 1.0 / 12, 1.0 / 8, 1.0 / 6, 1.0 / 4, 1.0 / 3, 1.0 / 2, 2.0 / 3, 1.0, 1.5, 2.0, 3.0, 4.0, 6.0, 8.0, 12.0, 16.0
} ;

double NextZoom (double Zoom, bool In)
{
  const int             count = sizeof (ZoomSteps) / sizeof (ZoomSteps [0]) ;

  // (a step counts as reached from a hair beside it)
  if (In)
  {
    for (int i = 0 ; i < count ; i++)
      if (ZoomSteps [i] > Zoom * 1.0001)
        return (ZoomSteps [i]) ;
  }
  else
  {
    for (int i = count - 1 ; i >= 0 ; i--)
      if (ZoomSteps [i] < Zoom * 0.9999)
        return (ZoomSteps [i]) ;
  }
  return (Zoom) ;
}

double FitZoom (unsigned Width, unsigned Height, int AvailableWidth, int AvailableHeight)
{
  double                x = (double) std::max (AvailableWidth, 1) / std::max (Width, 1u) ;
  double                y = (double) std::max (AvailableHeight, 1) / std::max (Height, 1u) ;

  return (std::min (1.0, std::min (x, y))) ;
}

int ZoomedSize (unsigned Size, double Zoom)
{
  return (std::max (1, (int) floor (Size * Zoom + 0.5))) ;
}

int KeepPoint (int Offset, int OldPoint, double OldZoom, double NewZoom, int NewPoint)
{
  return (std::max (0, (int) floor ((Offset + OldPoint) * NewZoom / OldZoom - NewPoint + 0.5))) ;
}

// ---- the pixels -------------------------------------------------------------------------------------------------------

void ExposureTable (double Factor, std::vector<unsigned char> *Table)
{
  Table->assign (65536, 0) ;                        // negative values and what is not a number: black
  for (unsigned h = 0 ; h <= 0x7bff ; h++)
  {
    double v = HdrPicture::FromHalf ((unsigned short) h) * Factor ;
    if (v >= 1.0)
      (*Table) [h] = 255 ;
    else
    {
      v = v <= 0.0031308 ? 12.92 * v : 1.055 * pow (v, 1.0 / 2.4) - 0.055 ;     // sRGB
      (*Table) [h] = (unsigned char) floor (v * 255.0 + 0.5) ;
    }
  }
  (*Table) [0x7c00] = 255 ;                         // infinity
}

PictureStore::PictureStore (unsigned width, unsigned height) :
  Width (width), Height (height), m_Pixels ((size_t) width * height * 4), m_HasAlpha (false)
{
}

void PictureStore::Put (unsigned x, unsigned y, float r, float g, float b, float a, bool Premultiplied)
{
  float                 in [4] = { r, g, b, a } ;
  float                 kept [4] ;

  if (x >= Width || y >= Height)
    return ;
  if (Premultiplied && a > 0.0f && a < 1.0f)
    for (int i = 0 ; i < 3 ; i++)
      in [i] /= a ;
  HdrPicture::Keep (in, true, kept) ;
  if (kept [3] < 1.0f)
    m_HasAlpha = true ;
  unsigned short *p = &m_Pixels [((size_t) y * Width + x) * 4] ;
  for (int i = 0 ; i < 4 ; i++)
    p [i] = HdrPicture::ToHalf (kept [i]) ;
}

void PictureStore::Get (unsigned x, unsigned y, float *rgba) const
{
  const unsigned short *p = &m_Pixels [((size_t) y * Width + x) * 4] ;

  for (int i = 0 ; i < 4 ; i++)
    rgba [i] = HdrPicture::FromHalf (p [i]) ;
}

void PictureStore::FloatRow (unsigned y, double Factor, float *Out) const
{
  const unsigned short *p = &m_Pixels [(size_t) y * Width * 4] ;
  const float           factor = (float) Factor ;

  for (unsigned x = 0 ; x < Width ; x++, p += 4, Out += 4)
  {
    Out [0] = HdrPicture::FromHalf (p [0]) * factor ;
    Out [1] = HdrPicture::FromHalf (p [1]) * factor ;
    Out [2] = HdrPicture::FromHalf (p [2]) * factor ;
    Out [3] = HdrPicture::FromHalf (p [3]) ;
  }
}

void PictureStore::ByteRow (unsigned y, const std::vector<unsigned char>& Table, unsigned char *Out) const
{
  const unsigned short  One = 0x3c00 ;              // 1.0
  const unsigned short *p = &m_Pixels [(size_t) y * Width * 4] ;

  for (unsigned x = 0 ; x < Width ; x++, p += 4, Out += 3)
  {
    Out [0] = Table [p [2]] ;
    Out [1] = Table [p [1]] ;
    Out [2] = Table [p [0]] ;
    if (p [3] < One)
    {
      // as WinLegacyDisplay::SetPixel () shows a render with an alpha channel
      unsigned alpha = (unsigned) (HdrPicture::FromHalf (p [3]) * 255.0f + 0.5f) ;
      unsigned back = (255 - alpha) * ((x & 8) == (y & 8) ? 0xff : 0xc0) ;
      for (int i = 0 ; i < 3 ; i++)
        Out [i] = (unsigned char) ((Out [i] * alpha + back) / 255) ;
    }
  }
}

// ---- what the window's title says -------------------------------------------------------------------------------------

std::wstring PictureTitle (const std::wstring& Name, unsigned Width, unsigned Height, double Zoom, int HalfStops)
{
  wchar_t               str [80] ;

  swprintf_s (str, L" (%u x %u) %.0f%%", Width, Height, Zoom * 100.0) ;
  std::wstring title = Name + str ;
  if (HalfStops != 0)
  {
    swprintf_s (str, L", exposure %+g", HalfStops / 2.0) ;
    title += str ;
  }
  return (title) ;
}

std::wstring PixelTitle (unsigned x, unsigned y, const float *rgba, bool Alpha)
{
  wchar_t               str [120] ;

  swprintf_s (str, L"%u, %u:", x, y) ;
  std::wstring title = str ;
  for (int i = 0 ; i < 3 ; i++)
  {
    // three digits: a 16-bit float has not many more
    swprintf_s (str, rgba [i] < 999.5f ? L" %.3g" : L" %.0f", rgba [i]) ;
    title += str ;
  }
  if (Alpha)
  {
    swprintf_s (str, L", alpha %.3g", rgba [3]) ;
    title += str ;
  }
  return (title) ;
}

}
