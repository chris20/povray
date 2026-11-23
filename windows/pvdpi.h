//******************************************************************************
///
/// @file windows/pvdpi.h
///
/// DPI helpers for POV-Ray for Windows and its editor: the window's DPI, pixel
/// scaling and the non-client metrics at a given DPI. Pure Win32, no pvengine
/// globals, so the editor test harness links it too. PROTOTYPE, round 3 (24 Nov 2026).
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

#ifndef PVDPI_H_INCLUDED
#define PVDPI_H_INCLUDED

#include <windows.h>

// the build targets _WIN32_WINNT=0x0501, which predates these
#ifndef WM_DPICHANGED
#define WM_DPICHANGED                 0x02E0
#endif
#ifndef WM_DPICHANGED_BEFOREPARENT
#define WM_DPICHANGED_BEFOREPARENT    0x02E2
#endif
#ifndef WM_DPICHANGED_AFTERPARENT
#define WM_DPICHANGED_AFTERPARENT     0x02E3
#endif

// All functions have C++ linkage in the global namespace, so the host (namespace povwin) and cmedit share them.
// The *ForDpi and GetDpiFor* functions of user32 are looked up at run time; on Windows before 10 (1607) the
// fall-back is the system DPI from GetDeviceCaps (LOGPIXELSY), which is what an unaware or system-aware process sees.

int  DpiForSystem (void) ;                         // the system DPI (96 for a DPI-unaware process)
int  DpiForWindowOrSystem (HWND Window) ;          // GetDpiForWindow, else the system DPI; Window may be NULL
int  ScaleForDpi (int Pixels, int Dpi) ;           // a size in 96-DPI pixels -> pixels at Dpi (MulDiv, rounded)
int  UnscaleForDpi (int Pixels, int Dpi) ;         // pixels at Dpi -> 96-DPI pixels
BOOL NonClientMetricsForDpi (NONCLIENTMETRICS *Metrics, int Dpi) ;   // fonts and sizes at Dpi
int  SystemMetricForDpi (int Index, int Dpi) ;     // round 4: GetSystemMetricsForDpi, else GetSystemMetrics rescaled
const char *DpiAwarenessText (void) ;              // "unaware", "system", "per-monitor", "per-monitor v2" (logging)

// Test hook (harness and the prototype's CM_TESTDPI only): while non-zero, DpiForSystem and DpiForWindowOrSystem
// report this value instead of the real one. It changes our own layout arithmetic only: comctl32 and Scintilla
// still read the real DPI.
void DpiTestOverride (int Dpi) ;
int  DpiTestOverrideValue (void) ;

#endif // PVDPI_H_INCLUDED
