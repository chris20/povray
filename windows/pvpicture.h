//******************************************************************************
///
/// @file windows/pvpicture.h
///
/// A picture file shown in the render window (Render > Open Picture): all of it
/// that needs no window. The size a file claims, checked before its reader takes
/// memory; the picture kept as 16-bit floats; exposure and zoom.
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

#ifndef PVPICTURE_H_INCLUDED
#define PVPICTURE_H_INCLUDED

#include <istream>
#include <string>
#include <vector>

namespace povwin
{

// ---- the file's header ------------------------------------------------------------------------------------------------

enum PictureKind { pkUnknown, pkOpenExr, pkRadiance, pkPng } ;

struct PictureHeader
{
  PictureKind           Kind ;
  unsigned long long    Width ;
  unsigned long long    Height ;
} ;

// The kind and the size an OpenEXR, a Radiance HDR or a PNG file claims, from its start. False when it is none of them
// (Kind is pkUnknown then) or its header is damaged.
bool ReadPictureHeader (std::istream& file, PictureHeader *header) ;

enum PictureProblem { ppNone, ppNoPixels, ppTooLarge, ppTooLittleMemory, ppCutShort } ;

// Whether a file with this header can be opened: asked before the file's reader takes memory for the size it claims.
// FileBytes is the size of the file, FreeBytes the memory that is free.
PictureProblem CheckPicture (const PictureHeader& header, unsigned long long FileBytes, unsigned long long FreeBytes) ;

// ---- exposure and zoom ------------------------------------------------------------------------------------------------

// The exposure is counted in half stops: two steps double the light.
const int               ExposureLimit = 24 ;
double ExposureFactor (int HalfStops) ;
int NextExposure (int HalfStops, int Steps) ;
// the step that a key (a virtual key code) asks for in the window of a picture: 1 brighter (B, E), -1 darker (D, Shift+E),
// 0 for any other key
int ExposureKey (unsigned Key, bool Shift) ;

// the next larger or smaller of the zoom steps (1/16 to 16 times); from a zoom between two of them, the nearer one that way
double NextZoom (double Zoom, bool In) ;
// the zoom that makes the whole picture fit, never above 1
double FitZoom (unsigned Width, unsigned Height, int AvailableWidth, int AvailableHeight) ;
// a picture's side at a zoom, in pixels of the screen: at least 1
int ZoomedSize (unsigned Size, double Zoom) ;
// the scroll offset at the new zoom that puts the point of the picture that was at OldPoint in the window to NewPoint
int KeepPoint (int Offset, int OldPoint, double OldZoom, double NewZoom, int NewPoint) ;

// ---- the pixels -------------------------------------------------------------------------------------------------------

// the 8-bit value (sRGB) for each 16-bit float at an exposure: indexed by the float's bits, 65,536 entries
void ExposureTable (double Factor, std::vector<unsigned char> *Table) ;

// The picture as it came from the file, whatever the exposure: four 16-bit floats a pixel (red, green, blue, alpha), rows
// from the top, linear, the colour not premultiplied, every value finite and not negative (HdrPicture::Keep()).
class PictureStore
{
  public:
    PictureStore (unsigned width, unsigned height) ;    // throws std::bad_alloc (or another exception of the library's)
    const unsigned Width ;
    const unsigned Height ;

    void Put (unsigned x, unsigned y, float r, float g, float b, float a, bool Premultiplied) ;
    void Get (unsigned x, unsigned y, float *rgba) const ;
    bool HasAlpha (void) const { return (m_HasAlpha) ; }        // a pixel that is not opaque has been put
    // a row for the HDR presenter: Width times red, green, blue, alpha, the colour times Factor
    void FloatRow (unsigned y, double Factor, float *Out) const ;
    // a row for the 8-bit picture: Width times blue, green, red, over the render window's checks where it is not opaque
    void ByteRow (unsigned y, const std::vector<unsigned char>& Table, unsigned char *Out) const ;

  private:
    std::vector<unsigned short> m_Pixels ;
    bool                  m_HasAlpha ;
} ;

// ---- what the window's title says -------------------------------------------------------------------------------------

std::wstring PictureTitle (const std::wstring& Name, unsigned Width, unsigned Height, double Zoom, int HalfStops) ;
// the pixel under the mouse: its place and its values as they are in the file
std::wstring PixelTitle (unsigned x, unsigned y, const float *rgba, bool Alpha) ;

}

#endif
