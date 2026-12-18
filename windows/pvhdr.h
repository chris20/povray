//******************************************************************************
///
/// @file windows/pvhdr.h
///
/// High dynamic range (HDR) in the render window: the picture as floats, and the
/// presenter that shows it through a Direct3D 11 swap chain in a child window
/// when the window's monitor is in HDR mode. Direct3D, DXGI and the shader
/// compiler are loaded at run time, only when a monitor is in HDR mode, and only
/// on Windows 10 1709 or later; everywhere else the render window paints with
/// GDI as before.
///
/// @copyright
/// @parblock
///
/// Persistence of Vision Ray Tracer ('POV-Ray') version 3.8.
/// Copyright 1991-2018 Persistence of Vision Raytracer Pty. Ltd.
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

#ifndef PVHDR_H_INCLUDED
#define PVHDR_H_INCLUDED

#include <windows.h>

#include <memory>
#include <mutex>
#include <vector>

namespace povwin
{

// [RenderWindow] HDRDisplay
enum { HdrOff = 0, HdrAutomatic = 1 } ;

// A render's picture as the HDR presenter shows it: four 16-bit floats a pixel (red, green, blue, alpha), rows from
// the top, as the render window's display is given them (linear, 1.0 the white of the 8-bit picture, the colour not
// premultiplied). Every value kept is finite: a colour channel is 0 to MaxValue (negative values are 0, as the 8-bit
// picture clips them), alpha 0 to 1 (1 when the render has no alpha channel), and where alpha is 0 the colour is 0.
// The display's thread puts pixels in (a real-time render's frames: the UI thread); the presenter takes the rectangle
// changed since it last looked, under the picture's lock, and reads the pixels after.
class HdrPicture
{
  public:
    static const float MaxValue ;
    static const unsigned MaxSide ;
    static const unsigned long long MaxPixels ;

    // whether a picture of this size is kept as floats at all (see MaxSide in pvhdr.cpp)
    static bool Fits (unsigned width, unsigned height) ;
    HdrPicture (unsigned width, unsigned height) ;  // throws std::bad_alloc (or another exception of the library's)
    const unsigned Width ;
    const unsigned Height ;

    void Clear (void) ;                             // no pixel yet (alpha 0: the background shows), all changed
    void Put (unsigned x, unsigned y, const float *pixel, bool useAlpha) ;
    void PutRectangle (unsigned x1, unsigned y1, unsigned x2, unsigned y2, const float *pixel, bool useAlpha) ;
    void PutBlock (unsigned x1, unsigned y1, unsigned x2, unsigned y2, const float *pixels, bool useAlpha) ;
    void PutFrame (const float *pixels, bool useAlpha) ;

    bool TakeChanged (RECT *changed) ;              // the rectangle changed since the last call (right, bottom exclusive)
    const unsigned short *Pixels (void) const { return (&m_Pixels [0]) ; }
    bool Bright (void) const { return (m_Bright) ; }      // a pixel above white since Clear()
    // every pixel since Clear() was kept: a picture with gaps is not shown (the 8-bit picture is, with GDI)
    bool Complete (void) const { return (m_Complete) ; }
    void SetIncomplete (void) { m_Complete = false ; }

    // one pixel as it is kept, and the 16-bit floats (exposed for the self-test)
    static void Keep (const float *in, bool useAlpha, float *out) ;
    static unsigned short ToHalf (float v) ;
    static float FromHalf (unsigned short h) ;

  private:
    void Changed (unsigned x1, unsigned y1, unsigned x2, unsigned y2) ;

    std::vector<unsigned short> m_Pixels ;
    std::mutex            m_Lock ;
    RECT                  m_Changed ;
    volatile bool         m_Bright ;
    volatile bool         m_Complete ;
} ;

// Where the render window shows the picture, in its client coordinates (the picture may reach beyond the client area
// when the window is scrolled), and the selection being dragged, if any
struct HdrView
{
  int                   Left ;
  int                   Top ;
  int                   Width ;
  int                   Height ;
  bool                  Band ;
  RECT                  BandRect ;                  // its corners, inclusive
} ;

// All of these are for the UI thread, except HdrKeepFloats().

// MainWindow gets the window properties PovHDR.* (for test tools only) and Message, posted the first time the presenter
// shows a picture
void HdrInitialise (HWND MainWindow, UINT Message) ;
void HdrShutdown (void) ;
// the settings, [RenderWindow] HDRDisplay (HdrOff, HdrAutomatic) and HDRHighlights (highlights up to 2, 4 or 8 times
// white; 0 up to the display's maximum)
void HdrSettings (int Mode, int Limit) ;
// whether a render's display keeps a float picture: HDR is Automatic and a monitor is in HDR mode (any thread)
bool HdrKeepFloats (void) ;
// the monitors looked at again (RenderWindow NULL: before the window is made); true when the render window's picture
// should be painted again (HDR switched on or off, another monitor, a new white level or peak)
bool HdrWatch (HWND RenderWindow) ;
// how often the render window looks again, in milliseconds: twice a second while its monitor is in HDR mode (the SDR
// white level changes without a message), every five seconds otherwise (with WM_DISPLAYCHANGE and WM_SETTINGCHANGE)
UINT HdrWatchInterval (void) ;
// the render window moved: true when it is now on another monitor and should be painted again
bool HdrWindowMoved (HWND RenderWindow) ;
// WM_PAINT: true when the presenter has shown the picture (and validated the window); false when GDI is to paint it
bool HdrPaint (HWND RenderWindow, const std::shared_ptr<HdrPicture>& Picture, const HdrView& View) ;
bool HdrPresenting (HWND RenderWindow) ;
void HdrWindowSized (HWND RenderWindow) ;
void HdrWindowGone (HWND RenderWindow) ;
// a render starts (what failed for the picture before may work for this one); at its end, whether it showed a
// picture above white in HDR (and the monitor's headroom: its peak in times white)
void HdrRenderStarts (void) ;
bool HdrShownBright (double *Headroom) ;
// for test tools only: what the monitors report, the pixels as kept and the presenter's shader read back, written to
// Path
bool HdrSelfTest (const char *Path) ;

// the shader's highlight roll-off: m (the brightest channel, in times white) above white rolled off towards limit
double RollOff (double m, double limit) ;

}

#endif
