//******************************************************************************
///
/// @file windows/pvdpi.cpp
///
/// DPI helpers for POV-Ray for Windows and its editor (see pvdpi.h).
/// PROTOTYPE, round 3 (24 Nov 2026).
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

#include <windows.h>
#include "pvdpi.h"

// The functions below are in user32 from Windows 10 1607 on. The build targets Windows XP, so they are looked up
// at run time (the same approach Scintilla takes in PlatWin.cxx; the code here is our own).
typedef UINT (WINAPI *GetDpiForWindowFn) (HWND) ;
typedef UINT (WINAPI *GetDpiForSystemFn) (void) ;
typedef BOOL (WINAPI *SystemParametersInfoForDpiFn) (UINT, UINT, PVOID, UINT, UINT) ;
typedef HANDLE (WINAPI *GetThreadDpiAwarenessContextFn) (void) ;
typedef int (WINAPI *GetAwarenessFromDpiAwarenessContextFn) (HANDLE) ;
typedef BOOL (WINAPI *AreDpiAwarenessContextsEqualFn) (HANDLE, HANDLE) ;
typedef int (WINAPI *GetSystemMetricsForDpiFn) (int, UINT) ;

static bool                                   Looked ;
static GetDpiForWindowFn                      pGetDpiForWindow ;
static GetDpiForSystemFn                      pGetDpiForSystem ;
static SystemParametersInfoForDpiFn           pSystemParametersInfoForDpi ;
static GetThreadDpiAwarenessContextFn         pGetThreadDpiAwarenessContext ;
static GetAwarenessFromDpiAwarenessContextFn  pGetAwarenessFromDpiAwarenessContext ;
static AreDpiAwarenessContextsEqualFn         pAreDpiAwarenessContextsEqual ;
static GetSystemMetricsForDpiFn               pGetSystemMetricsForDpi ;
static int                                    TestDpi ;

static void LookUp (void)
{
  if (Looked)
    return ;
  Looked = true ;
  HMODULE user32 = GetModuleHandleA ("user32.dll") ;
  if (user32 == NULL)
    return ;
  pGetDpiForWindow = (GetDpiForWindowFn) GetProcAddress (user32, "GetDpiForWindow") ;
  pGetDpiForSystem = (GetDpiForSystemFn) GetProcAddress (user32, "GetDpiForSystem") ;
  pSystemParametersInfoForDpi = (SystemParametersInfoForDpiFn) GetProcAddress (user32, "SystemParametersInfoForDpi") ;
  pGetThreadDpiAwarenessContext = (GetThreadDpiAwarenessContextFn) GetProcAddress (user32, "GetThreadDpiAwarenessContext") ;
  pGetAwarenessFromDpiAwarenessContext = (GetAwarenessFromDpiAwarenessContextFn) GetProcAddress (user32, "GetAwarenessFromDpiAwarenessContext") ;
  pAreDpiAwarenessContextsEqual = (AreDpiAwarenessContextsEqualFn) GetProcAddress (user32, "AreDpiAwarenessContextsEqual") ;
  pGetSystemMetricsForDpi = (GetSystemMetricsForDpiFn) GetProcAddress (user32, "GetSystemMetricsForDpi") ;
}

void DpiTestOverride (int Dpi)
{
  TestDpi = Dpi > 0 ? Dpi : 0 ;
}

int DpiTestOverrideValue (void)
{
  return (TestDpi) ;
}

int DpiForSystem (void)
{
  int         dpi = 0 ;

  if (TestDpi != 0)
    return (TestDpi) ;
  LookUp () ;
  if (pGetDpiForSystem != NULL)
    dpi = (int) pGetDpiForSystem () ;
  if (dpi <= 0)
  {
    HDC hdc = GetDC (NULL) ;
    dpi = GetDeviceCaps (hdc, LOGPIXELSY) ;
    ReleaseDC (NULL, hdc) ;
  }
  return (dpi > 0 ? dpi : 96) ;
}

int DpiForWindowOrSystem (HWND Window)
{
  int         dpi = 0 ;

  if (TestDpi != 0)
    return (TestDpi) ;
  LookUp () ;
  if (Window != NULL && pGetDpiForWindow != NULL)
    dpi = (int) pGetDpiForWindow (Window) ;
  return (dpi > 0 ? dpi : DpiForSystem ()) ;
}

int ScaleForDpi (int Pixels, int Dpi)
{
  return (MulDiv (Pixels, Dpi > 0 ? Dpi : 96, 96)) ;
}

int UnscaleForDpi (int Pixels, int Dpi)
{
  return (MulDiv (Pixels, 96, Dpi > 0 ? Dpi : 96)) ;
}

static void ScaleLogFont (LOGFONT *lf, int From, int To)
{
  lf->lfHeight = MulDiv (lf->lfHeight, To, From) ;
  lf->lfWidth = MulDiv (lf->lfWidth, To, From) ;
}

BOOL NonClientMetricsForDpi (NONCLIENTMETRICS *Metrics, int Dpi)
{
  LookUp () ;
  Metrics->cbSize = sizeof (NONCLIENTMETRICS) ;
  if (pSystemParametersInfoForDpi != NULL && pSystemParametersInfoForDpi (SPI_GETNONCLIENTMETRICS, sizeof (NONCLIENTMETRICS), Metrics, 0, Dpi))
    return (TRUE) ;
  // older Windows: the metrics come at the system DPI; scale the fonts (the sizes are not used by our callers)
  Metrics->cbSize = sizeof (NONCLIENTMETRICS) ;
  if (!SystemParametersInfo (SPI_GETNONCLIENTMETRICS, sizeof (NONCLIENTMETRICS), Metrics, 0))
    return (FALSE) ;
  int system = TestDpi ;
  TestDpi = 0 ;
  int from = DpiForSystem () ;
  TestDpi = system ;
  if (from != Dpi)
  {
    ScaleLogFont (&Metrics->lfCaptionFont, from, Dpi) ;
    ScaleLogFont (&Metrics->lfSmCaptionFont, from, Dpi) ;
    ScaleLogFont (&Metrics->lfMenuFont, from, Dpi) ;
    ScaleLogFont (&Metrics->lfStatusFont, from, Dpi) ;
    ScaleLogFont (&Metrics->lfMessageFont, from, Dpi) ;
  }
  return (TRUE) ;
}

// round 4 (coder D): a system metric (SM_CXDRAG, ...) for a window at Dpi. GetSystemMetrics gives it at the system DPI.
int SystemMetricForDpi (int Index, int Dpi)
{
  LookUp () ;
  if (TestDpi == 0 && pGetSystemMetricsForDpi != NULL && Dpi > 0)
    return (pGetSystemMetricsForDpi (Index, (UINT) Dpi)) ;
  int system = TestDpi ;
  TestDpi = 0 ;
  int from = DpiForSystem () ;
  TestDpi = system ;
  return (MulDiv (GetSystemMetrics (Index), Dpi > 0 ? Dpi : from, from)) ;
}

const char *DpiAwarenessText (void)
{
  LookUp () ;
  if (pGetThreadDpiAwarenessContext == NULL || pGetAwarenessFromDpiAwarenessContext == NULL)
    return ("unknown (no API)") ;
  HANDLE context = pGetThreadDpiAwarenessContext () ;
  if (pAreDpiAwarenessContextsEqual != NULL && pAreDpiAwarenessContextsEqual (context, (HANDLE) (LONG_PTR) -4))
    return ("per-monitor v2") ;
  switch (pGetAwarenessFromDpiAwarenessContext (context))
  {
    case 0 :
         return ("unaware") ;
    case 1 :
         return ("system") ;
    case 2 :
         return ("per-monitor") ;
  }
  return ("unknown") ;
}
