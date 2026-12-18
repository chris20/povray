//******************************************************************************
///
/// @file windows/pvhdr.cpp
///
/// High dynamic range (HDR) in the render window: the picture as floats, and the
/// presenter that shows it through a Direct3D 11 flip-model swap chain in 16-bit
/// float scRGB, in a child window that covers the render window's client area.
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

// What a scene value means on the screen: 1.0 is shown at Windows' SDR white level (the "SDR content brightness"
// the user has set), so a picture that stays within 0..1 looks as it does with GDI, and values above 1.0 are brighter,
// up to the monitor's peak. Above white the brightest channel of a pixel rolls off smoothly towards a limit: the
// setting "highlights up to N times white", or the monitor's peak (its headroom: peak / white) by default, so nothing
// is clipped hard and the highlights people have (2 or 4 times white) keep their brightness. The curve is tanh, whose
// slope is 1 at white: values up to white do not change at all, those just above it hardly.
//
// When the presenter is used: HDR is Automatic, Windows is 10 1709 or later, the session is not remote, the render
// window's monitor is in HDR mode (Windows' DisplayConfig, confirmed by DXGI's output description), the window shows
// a picture whose every pixel was given as floats, and creating the device and swap chain worked. Otherwise, and
// whenever presenting that picture fails or the device is lost twice, the render window paints it with GDI as it
// always has (the next render tries again). Windows documents no notification for HDR switched on or off, nor for a
// new SDR white level or peak: the monitors are looked at again twice a second while the window's monitor is in HDR
// mode, every five seconds otherwise, and at once on WM_DISPLAYCHANGE, WM_SETTINGCHANGE, at each render's start and
// when the window moves to another monitor.
//
// The swap chain owns its window, and GDI drawing into that window is ignored: the presenter has a child window of its
// own over the render window's client area, which lets the mouse through to the render window (HTTRANSPARENT), so its
// frame, scroll bars, menu, keys and mouse handling stay as they are. Zoom, scrolling, the alpha checkerboard and the
// selection being dragged are drawn by the shader.
//
// Direct3D 11, DXGI and the shader compiler are system DLLs, loaded at run time (as mpv does) and only once a monitor
// is in HDR mode. This file compiles against the Windows 10 headers on its own; the rest of the program targets
// Windows XP.

#undef WINVER
#undef _WIN32_WINNT
#define WINVER       0x0A00
#define _WIN32_WINNT 0x0A00
#ifndef NOMINMAX
  #define NOMINMAX
#endif

#include <windows.h>
#include <d3d11.h>
#include <dxgi1_6.h>
#include <d3dcompiler.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "pvhdr.h"

namespace povwin
{

////////////////////////////////////////////////////////////////////////////////////////
//
// The picture
//
////////////////////////////////////////////////////////////////////////////////////////

// the largest value a channel keeps: the largest 16-bit float, far above any display's peak
const float HdrPicture::MaxValue = 65504.0f ;

// The largest picture kept as floats: the largest texture Direct3D 11 makes (D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION),
// since a larger picture could never be shown. In the 32-bit build also no more than 16 M pixels (4096 x 4096: 128 MB
// at 8 bytes a pixel), which keeps the address space for the render itself and is the size of a single resource
// Direct3D 11 always allows (128 MiB), so that what is kept can also be shown.
const unsigned HdrPicture::MaxSide = 16384 ;
#ifdef _WIN64
const unsigned long long HdrPicture::MaxPixels = 16384ull * 16384ull ;
#else
const unsigned long long HdrPicture::MaxPixels = 4096ull * 4096ull ;
#endif

// a pixel counts as brighter than white when what shows of it over a white background is above white by this much
static const float BrightMargin = 0.01f ;

bool HdrPicture::Fits (unsigned width, unsigned height)
{
  return (width > 0 && height > 0 && width <= MaxSide && height <= MaxSide &&
          (unsigned long long) width * height <= MaxPixels) ;
}

HdrPicture::HdrPicture (unsigned width, unsigned height) :
  Width (width),
  Height (height),
  m_Pixels (size_t (width) * height * 4)
{
  Clear () ;
}

void HdrPicture::Keep (const float *in, bool useAlpha, float *out)
{
  float a = useAlpha ? in [3] : 1.0f ;

  // a NaN fails every comparison: it becomes 0, as does a colour where alpha is 0 (it has no meaning there and can
  // be huge or not a number)
  if (!(a > 0.0f))
    a = 0.0f ;
  else if (a > 1.0f)
    a = 1.0f ;
  for (int i = 0 ; i < 3 ; i++)
  {
    float v = in [i] ;
    out [i] = (a == 0.0f || !(v > 0.0f)) ? 0.0f : (v < MaxValue ? v : MaxValue) ;
  }
  out [3] = a ;
}

// A value Keep() gives (finite, 0 to MaxValue) as a 16-bit float, rounded to the nearest (ties to even). Done here
// rather than with the F16C instructions, which the builds cannot assume.
unsigned short HdrPicture::ToHalf (float v)
{
  unsigned int f ;

  memcpy (&f, &v, sizeof (f)) ;
  if (f < 0x38800000u)
  {
    // below the smallest normal 16-bit float, 2^-14: a multiple of 2^-24. The product and the difference are exact,
    // so a tie is seen as one and goes to the even code, as in the normal range below.
    float x = v * 16777216.0f ;
    unsigned int h = (unsigned int) x ;
    float rest = x - (float) h ;
    if (rest > 0.5f || (rest == 0.5f && (h & 1) != 0))
      h++ ;
    return ((unsigned short) h) ;
  }
  // the exponent's bias 127 becomes 15 (0x38000000 is 112 << 23), and the mantissa loses 13 bits
  unsigned int h = (f - 0x38000000u) >> 13 ;
  unsigned int rest = f & 0x1fffu ;
  if (rest > 0x1000u || (rest == 0x1000u && (h & 1) != 0))
    h++ ;
  return ((unsigned short) h) ;
}

float HdrPicture::FromHalf (unsigned short h)
{
  unsigned e = (h >> 10) & 31 ;
  unsigned m = h & 1023 ;
  float v = e == 0 ? ldexpf ((float) m, -24) : e == 31 ? std::numeric_limits<float>::infinity () : ldexpf ((float) (m | 1024), (int) e - 25) ;
  return ((h & 0x8000) != 0 ? -v : v) ;
}

static inline bool IsBright (const float *p)
{
  return (p [3] * (std::max (p [0], std::max (p [1], p [2])) - 1.0f) > BrightMargin) ;
}

static inline void Store (const float *kept, unsigned short *out)
{
  for (int i = 0 ; i < 4 ; i++)
    out [i] = HdrPicture::ToHalf (kept [i]) ;
}

void HdrPicture::Clear (void)
{
  std::fill (m_Pixels.begin (), m_Pixels.end (), (unsigned short) 0) ;
  m_Bright = false ;
  m_Complete = true ;
  std::lock_guard<std::mutex> lock (m_Lock) ;
  SetRect (&m_Changed, 0, 0, Width, Height) ;
}

void HdrPicture::Changed (unsigned x1, unsigned y1, unsigned x2, unsigned y2)
{
  std::lock_guard<std::mutex> lock (m_Lock) ;
  RECT r = { LONG (x1), LONG (y1), LONG (x2) + 1, LONG (y2) + 1 } ;
  if (IsRectEmpty (&m_Changed))
    m_Changed = r ;
  else
    UnionRect (&m_Changed, &m_Changed, &r) ;
}

bool HdrPicture::TakeChanged (RECT *changed)
{
  std::lock_guard<std::mutex> lock (m_Lock) ;
  if (IsRectEmpty (&m_Changed))
    return (false) ;
  *changed = m_Changed ;
  SetRectEmpty (&m_Changed) ;
  return (true) ;
}

void HdrPicture::Put (unsigned x, unsigned y, const float *pixel, bool useAlpha)
{
  float kept [4] ;

  if (x >= Width || y >= Height)
    return ;
  Keep (pixel, useAlpha, kept) ;
  Store (kept, &m_Pixels [(size_t (y) * Width + x) * 4]) ;
  if (IsBright (kept))
    m_Bright = true ;
  Changed (x, y, x, y) ;
}

void HdrPicture::PutRectangle (unsigned x1, unsigned y1, unsigned x2, unsigned y2, const float *pixel, bool useAlpha)
{
  float kept [4] ;
  unsigned short half [4] ;

  if (x1 >= Width || y1 >= Height || x2 < x1 || y2 < y1)
    return ;
  x2 = std::min (x2, Width - 1) ;
  y2 = std::min (y2, Height - 1) ;
  Keep (pixel, useAlpha, kept) ;
  Store (kept, half) ;
  if (IsBright (kept))
    m_Bright = true ;
  for (unsigned y = y1 ; y <= y2 ; y++)
    for (unsigned x = x1 ; x <= x2 ; x++)
      memcpy (&m_Pixels [(size_t (y) * Width + x) * 4], half, sizeof (half)) ;
  Changed (x1, y1, x2, y2) ;
}

void HdrPicture::PutBlock (unsigned x1, unsigned y1, unsigned x2, unsigned y2, const float *pixels, bool useAlpha)
{
  float kept [4] ;
  bool bright = false ;

  if (x2 < x1 || y2 < y1 || x1 >= Width || y1 >= Height)
    return ;
  for (unsigned y = y1 ; y <= y2 ; y++)
  {
    for (unsigned x = x1 ; x <= x2 ; x++, pixels += 4)
    {
      if (x >= Width || y >= Height)
        continue ;
      Keep (pixels, useAlpha, kept) ;
      Store (kept, &m_Pixels [(size_t (y) * Width + x) * 4]) ;
      bright = bright || IsBright (kept) ;
    }
  }
  if (bright)
    m_Bright = true ;
  Changed (x1, y1, std::min (x2, Width - 1), std::min (y2, Height - 1)) ;
}

void HdrPicture::PutFrame (const float *pixels, bool useAlpha)
{
  float kept [4] ;
  bool bright = false ;
  unsigned short *p = &m_Pixels [0] ;

  for (size_t i = size_t (Width) * Height ; i > 0 ; i--, p += 4, pixels += 4)
  {
    Keep (pixels, useAlpha, kept) ;
    Store (kept, p) ;
    bright = bright || IsBright (kept) ;
  }
  // a real-time render's frame replaces the last: whether it is bright is the newest frame's
  m_Bright = bright ;
  Changed (0, 0, Width - 1, Height - 1) ;
}

////////////////////////////////////////////////////////////////////////////////////////
//
// Run-time loading
//
////////////////////////////////////////////////////////////////////////////////////////

namespace
{

// a minimal COM pointer (WRL's ComPtr needs newer Windows targets than the rest of the program has)
template <class T> class ComPtr
{
  public:
    ComPtr () : m_P (NULL) {}
    ComPtr (const ComPtr &o) : m_P (o.m_P) { if (m_P != NULL) m_P->AddRef () ; }
    ~ComPtr () { Reset () ; }
    ComPtr &operator= (const ComPtr &o) { if (o.m_P != NULL) o.m_P->AddRef () ; Reset () ; m_P = o.m_P ; return (*this) ; }
    void Reset (void) { if (m_P != NULL) { T *p = m_P ; m_P = NULL ; p->Release () ; } }
    T *Get (void) const { return (m_P) ; }
    T *operator-> () const { return (m_P) ; }
    T **operator& () { Reset () ; return (&m_P) ; }
    explicit operator bool () const { return (m_P != NULL) ; }
    template <class U> HRESULT As (U **p) const { return (m_P->QueryInterface (__uuidof (U), (void **) p)) ; }
  private:
    T *m_P ;
} ;

typedef HRESULT (WINAPI *CreateFactory1Fn) (REFIID, void **) ;
typedef HRESULT (WINAPI *CreateFactory2Fn) (UINT, REFIID, void **) ;
typedef LONG (WINAPI *GetBufferSizesFn) (UINT32, UINT32 *, UINT32 *) ;
typedef LONG (WINAPI *QueryConfigFn) (UINT32, UINT32 *, DISPLAYCONFIG_PATH_INFO *, UINT32 *, DISPLAYCONFIG_MODE_INFO *, DISPLAYCONFIG_TOPOLOGY_ID *) ;
typedef LONG (WINAPI *GetDeviceInfoFn) (DISPLAYCONFIG_DEVICE_INFO_HEADER *) ;
typedef LONG (WINAPI *RtlGetVersionFn) (OSVERSIONINFOW *) ;

// DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO_2 (type 15, Windows 11 24H2), declared here so that it does not depend on the
// SDK's NTDDI_VERSION; its layout as in wingdi.h of SDK 10.0.26100
struct AdvancedColorInfo2
{
  DISPLAYCONFIG_DEVICE_INFO_HEADER  header ;
  UINT32                            bits ;              // bit 4: HDR supported
  UINT32                            colorEncoding ;
  UINT32                            bitsPerColorChannel ;
  UINT32                            activeColorMode ;   // 0 SDR, 1 WCG, 2 HDR
} ;

// what Windows says about one monitor
struct Monitor
{
  std::wstring          Device ;                    // GDI name, "\\.\DISPLAY1"
  bool                  Capable ;                   // can show HDR (on or off)
  bool                  Hdr ;                       // is in HDR mode
  float                 White ;                     // the SDR white level, nits
  float                 Peak ;                      // nits, from DXGI (0: not read)
} ;

// the render window's monitor as last looked at
struct WindowState
{
  HMONITOR              Handle ;
  bool                  Hdr ;
  float                 White ;
  float                 Peak ;
} ;

// what the shader is given: 4 x float4
struct Constants
{
  float                 Dest [4] ;                  // the picture's left, top, width, height in the window (pixels)
  float                 Image [4] ;                 // its width and height (pixels); 1 while a selection is dragged
  float                 Band [4] ;                  // the selection's left, top, right, bottom (pixels, inclusive)
  float                 Tone [4] ;                  // scRGB of white; the limit in times white; the background's shades
} ;

// the presenter of one render window
struct Presenter
{
  HWND                                Parent ;
  HWND                                Child ;
  ComPtr<ID3D11Device>                Device ;
  ComPtr<ID3D11DeviceContext>         Context ;
  ComPtr<IDXGIFactory2>               Factory ;
  ComPtr<IDXGISwapChain1>             Chain ;
  ComPtr<ID3D11RenderTargetView>      Target ;
  ComPtr<ID3D11VertexShader>          Vertex ;
  ComPtr<ID3D11PixelShader>           Pixel ;
  ComPtr<ID3D11Buffer>                Buffer ;
  ComPtr<ID3D11Texture2D>             Texture ;
  ComPtr<ID3D11ShaderResourceView>    TextureView ;
  const HdrPicture                    *Uploaded ;   // the picture in the texture
  unsigned                            TextureWidth ;
  unsigned                            TextureHeight ;
  UINT                                ChainWidth ;
  UINT                                ChainHeight ;
  HANDLE                              Waitable ;
  DWORD                               OccludedSince ;
  bool                                Occluded ;    // the last present went nowhere
  // presents went nowhere for a while with the window visible (a locked screen): none is made, nor anything drawn,
  // until a test present says one would be shown
  bool                                Parked ;
  bool                                Retested ;    // drawn again after a test present said so
  bool                                TestUseless ; // ... and that went nowhere all the same: not tested again
} ;

const UINT                  ChainFlags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT ;
const wchar_t               ChildClass [] = L"PovHdrPicture" ;
// the two shades of the checkerboard behind a picture with alpha: the 8-bit picture's 255 and 192, as Windows shows
// them (sRGB), in linear light
const float                 CheckerLight = 1.0f ;
const float                 CheckerDark = 0.527115f ;

HWND                        MainWindow ;
UINT                        NoticeMessage ;
int                         Mode = HdrAutomatic ;
int                         Limit ;
std::atomic<bool>           KeepFloats ;

int                         Usable = -1 ;           // Windows 10 1709 or later, not a remote session (-1 not known)
// For test tools only: POVWIN_HDR_SIMULATE ("white,peak" in nits) has every monitor report HDR mode with those
// values (a hidden desktop shows nothing, and presents that go nowhere count as shown), or "sdr" every monitor SDR
// mode (also in a remote session); POVWIN_HDR_FAIL_STARTS (a number) makes that many of the presenter's starts fail,
// as a device or swap chain that cannot be made would
bool                        Simulated ;
bool                        SimulatedSdr ;
float                       SimulatedWhite ;
float                       SimulatedPeak ;
int                         FailStarts ;

HMODULE                     D3D11Dll ;
HMODULE                     DxgiDll ;
HMODULE                     CompilerDll ;
PFN_D3D11_CREATE_DEVICE     CreateDevice ;
CreateFactory1Fn            CreateFactory1 ;
CreateFactory2Fn            CreateFactory2 ;
pD3DCompile                 CompileShader ;
int                         ApiState ;              // 0 not loaded yet, 1 loaded, -1 not available
LONG                        ConfigError ;           // DisplayConfig's last error (for the self-test)
ComPtr<IDXGIFactory1>       InfoFactory ;           // for the outputs' descriptions (made again when not current)
ComPtr<ID3DBlob>            VertexCode ;
ComPtr<ID3DBlob>            PixelCode ;

bool                        AnyHdr ;                // a monitor is in HDR mode
WindowState                 Shown ;                 // the render window's monitor
Presenter                   *Current ;
// presenting failed (the device, the swap chain or the texture could not be made, or the device was lost twice):
// this picture is painted with GDI, until the next render starts, the monitors change or a setting does
bool                        Failed ;
unsigned                    Created ;
unsigned                    Released ;
unsigned                    Presents ;
unsigned                    OccludedPresents ;
unsigned                    Lost ;
unsigned                    Polls ;                 // the monitors looked at for the render window (for test tools)
bool                        Engaged ;               // a picture was shown in HDR this session
bool                        ShownBright ;           // ... with highlights, since the render started

bool LoadApi (void)
{
  if (ApiState != 0)
    return (ApiState > 0) ;
  ApiState = -1 ;
  // from System32 only: they are system DLLs
  D3D11Dll = LoadLibraryExW (L"d3d11.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32) ;
  DxgiDll = LoadLibraryExW (L"dxgi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32) ;
  CompilerDll = LoadLibraryExW (L"d3dcompiler_47.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32) ;
  if (D3D11Dll == NULL || DxgiDll == NULL || CompilerDll == NULL)
    return (false) ;
  CreateDevice = (PFN_D3D11_CREATE_DEVICE) GetProcAddress (D3D11Dll, "D3D11CreateDevice") ;
  CreateFactory1 = (CreateFactory1Fn) GetProcAddress (DxgiDll, "CreateDXGIFactory1") ;
  CreateFactory2 = (CreateFactory2Fn) GetProcAddress (DxgiDll, "CreateDXGIFactory2") ;
  CompileShader = (pD3DCompile) GetProcAddress (CompilerDll, "D3DCompile") ;
  if (CreateDevice == NULL || CreateFactory1 == NULL || CompileShader == NULL)
    return (false) ;
  ApiState = 1 ;
  return (true) ;
}

HRESULT NewFactory (ComPtr<IDXGIFactory1> &factory)
{
  if (CreateFactory2 != NULL)
    return (CreateFactory2 (0, __uuidof (IDXGIFactory1), (void **) &factory)) ;
  return (CreateFactory1 (__uuidof (IDXGIFactory1), (void **) &factory)) ;
}

// Windows 10 1709 (build 16299) or later, and not a remote session (there every present is reported hidden and DXGI
// lists no output)
bool IsUsable (void)
{
  if (Usable < 0)
  {
    OSVERSIONINFOW v ;
    memset (&v, 0, sizeof (v)) ;
    v.dwOSVersionInfoSize = sizeof (v) ;
    RtlGetVersionFn get = (RtlGetVersionFn) GetProcAddress (GetModuleHandleW (L"ntdll.dll"), "RtlGetVersion") ;
    Usable = get != NULL && get (&v) == 0 && (v.dwMajorVersion > 10 || (v.dwMajorVersion == 10 && v.dwBuildNumber >= 16299)) ;
    // for test tools only (see Simulated above)
    const char *s = getenv ("POVWIN_HDR_SIMULATE") ;
    if (Usable && s != NULL && sscanf (s, "%f,%f", &SimulatedWhite, &SimulatedPeak) == 2 && SimulatedWhite > 0 && SimulatedPeak > 0)
      Simulated = true ;
    else if (Usable && s != NULL && strcmp (s, "sdr") == 0)
      Simulated = SimulatedSdr = true ;
    s = getenv ("POVWIN_HDR_FAIL_STARTS") ;
    if (s != NULL)
      FailStarts = atoi (s) ;
  }
  return (Usable > 0 && (Simulated || GetSystemMetrics (SM_REMOTESESSION) == 0)) ;
}

// The monitors as DisplayConfig describes them (user32, Windows 7 and later: nothing is loaded for it). False if it
// could not be read (a hidden desktop or a remote session may be refused).
bool ReadMonitors (std::vector<Monitor> *list)
{
  static GetBufferSizesFn   sizes ;
  static QueryConfigFn      query ;
  static GetDeviceInfoFn    info ;
  UINT32                    pathCount = 0 ;
  UINT32                    modeCount = 0 ;

  list->clear () ;
  if (info == NULL)
  {
    HMODULE user = GetModuleHandleW (L"user32.dll") ;
    sizes = (GetBufferSizesFn) GetProcAddress (user, "GetDisplayConfigBufferSizes") ;
    query = (QueryConfigFn) GetProcAddress (user, "QueryDisplayConfig") ;
    info = (GetDeviceInfoFn) GetProcAddress (user, "DisplayConfigGetDeviceInfo") ;
    if (sizes == NULL || query == NULL || info == NULL)
    {
      info = NULL ;
      return (false) ;
    }
  }
  if ((ConfigError = sizes (QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount)) != ERROR_SUCCESS)
    return (false) ;
  std::vector<DISPLAYCONFIG_PATH_INFO> paths (pathCount + 1) ;
  std::vector<DISPLAYCONFIG_MODE_INFO> modes (modeCount + 1) ;
  if ((ConfigError = query (QDC_ONLY_ACTIVE_PATHS, &pathCount, &paths [0], &modeCount, &modes [0], NULL)) != ERROR_SUCCESS)
    return (false) ;
  for (UINT32 i = 0 ; i < pathCount ; i++)
  {
    const DISPLAYCONFIG_PATH_INFO &path = paths [i] ;
    Monitor m ;
    m.Capable = m.Hdr = false ;
    m.White = 80.0f ;
    m.Peak = 0.0f ;

    DISPLAYCONFIG_SOURCE_DEVICE_NAME source ;
    memset (&source, 0, sizeof (source)) ;
    source.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME ;
    source.header.size = sizeof (source) ;
    source.header.adapterId = path.sourceInfo.adapterId ;
    source.header.id = path.sourceInfo.id ;
    if (info (&source.header) != ERROR_SUCCESS)
      continue ;
    m.Device = source.viewGdiDeviceName ;

    // HDR: Windows 11 24H2 says so directly; before it, advanced colour supported and on without being the wide
    // colour gamut forced on an SDR monitor (Blender's rule)
    AdvancedColorInfo2 colour2 ;
    memset (&colour2, 0, sizeof (colour2)) ;
    colour2.header.type = (DISPLAYCONFIG_DEVICE_INFO_TYPE) 15 ;
    colour2.header.size = sizeof (colour2) ;
    colour2.header.adapterId = path.targetInfo.adapterId ;
    colour2.header.id = path.targetInfo.id ;
    if (info (&colour2.header) == ERROR_SUCCESS)
    {
      m.Capable = (colour2.bits & 0x10) != 0 ;
      m.Hdr = colour2.activeColorMode == 2 ;
    }
    else
    {
      DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO colour ;
      memset (&colour, 0, sizeof (colour)) ;
      colour.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO ;
      colour.header.size = sizeof (colour) ;
      colour.header.adapterId = path.targetInfo.adapterId ;
      colour.header.id = path.targetInfo.id ;
      if (info (&colour.header) == ERROR_SUCCESS)
      {
        m.Capable = colour.advancedColorSupported && !colour.wideColorEnforced ;
        m.Hdr = m.Capable && colour.advancedColorEnabled ;
      }
    }

    DISPLAYCONFIG_SDR_WHITE_LEVEL white ;
    memset (&white, 0, sizeof (white)) ;
    white.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL ;
    white.header.size = sizeof (white) ;
    white.header.adapterId = path.targetInfo.adapterId ;
    white.header.id = path.targetInfo.id ;
    if (info (&white.header) == ERROR_SUCCESS && white.SDRWhiteLevel > 0)
      m.White = white.SDRWhiteLevel / 1000.0f * 80.0f ;
    list->push_back (m) ;
  }
  return (true) ;
}

// DXGI's description of the output showing a monitor: whether it is in HDR mode (PQ, BT.2020) and its peak in nits.
// False if no output shows it (a remote session) or DXGI 1.6 is not there.
bool ReadOutput (HMONITOR monitor, bool *hdr, float *peak)
{
  if (!LoadApi ())
    return (false) ;
  // the factory's outputs are a snapshot: a new one when Windows says it is out of date (it does so for a new SDR
  // white level and peak too)
  if (!InfoFactory || !InfoFactory->IsCurrent ())
    if (FAILED (NewFactory (InfoFactory)))
      return (false) ;
  for (UINT a = 0 ; ; a++)
  {
    ComPtr<IDXGIAdapter1> adapter ;
    if (FAILED (InfoFactory->EnumAdapters1 (a, &adapter)))
      break ;
    for (UINT o = 0 ; ; o++)
    {
      ComPtr<IDXGIOutput> output ;
      if (FAILED (adapter->EnumOutputs (o, &output)))
        break ;
      DXGI_OUTPUT_DESC d ;
      if (FAILED (output->GetDesc (&d)) || d.Monitor != monitor)
        continue ;
      ComPtr<IDXGIOutput6> output6 ;
      DXGI_OUTPUT_DESC1 d1 ;
      if (FAILED (output.As (&output6)) || FAILED (output6->GetDesc1 (&d1)))
        return (false) ;
      *hdr = d1.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020 ;
      *peak = d1.MaxLuminance ;
      return (true) ;
    }
  }
  return (false) ;
}

std::wstring DeviceName (HMONITOR monitor)
{
  MONITORINFOEXW mi ;
  memset (&mi, 0, sizeof (mi)) ;
  mi.cbSize = sizeof (mi) ;
  return (GetMonitorInfoW (monitor, &mi) ? std::wstring (mi.szDevice) : std::wstring ()) ;
}

// the headroom: the peak in times white (at least 1); a monitor that gives no peak is taken to reach 1000 nits
double Headroom (const WindowState &s)
{
  double peak = s.Peak >= 1.0f ? s.Peak : 1000.0 ;
  return (std::max (1.0, peak / std::max (1.0f, s.White))) ;
}

// the limit the shader rolls highlights off towards, in times white: the setting, but never above the monitor's peak
float EffectiveLimit (const WindowState &s)
{
  double headroom = Headroom (s) ;
  return ((float) (Limit > 0 ? std::min ((double) Limit, headroom) : headroom)) ;
}

const char *PropertyNames [] = { "PovHDR.Keep", "PovHDR.AnyHdr", "PovHDR.Monitor", "PovHDR.White", "PovHDR.Peak",
                                "PovHDR.Presenting", "PovHDR.Failed", "PovHDR.Created", "PovHDR.Released",
                                "PovHDR.Presents", "PovHDR.Occluded", "PovHDR.Lost", "PovHDR.Simulated",
                                "PovHDR.Polls", "PovHDR.Interval", "PovHDR.Parked" } ;
const size_t PropertyCount = sizeof (PropertyNames) / sizeof (PropertyNames [0]) ;
unsigned PropertyValues [PropertyCount] ;
bool PropertiesSet ;

// how often the render window looks at the monitors again: twice a second while its monitor is in HDR mode (the SDR
// white level and the peak change without a message), every five seconds otherwise (a switch to HDR, a monitor
// plugged in, is also looked at on WM_DISPLAYCHANGE and WM_SETTINGCHANGE: see the main window)
UINT Interval (void)
{
  return (Mode == HdrAutomatic && Usable > 0 && Shown.Hdr ? 500 : 5000) ;
}

// For test tools only: the presenter's state as window properties PovHDR.* of the main window (the white level and
// the peak in tenths of a nit), set when they change
void Properties (void)
{
  unsigned values [PropertyCount] = { KeepFloats ? 1u : 0u, AnyHdr ? 1u : 0u, Shown.Hdr ? 1u : 0u,
                                      (unsigned) (Shown.White * 10.0f + 0.5f), (unsigned) (Shown.Peak * 10.0f + 0.5f),
                                      Current != NULL ? 1u : 0u, Failed ? 1u : 0u, Created, Released, Presents,
                                      OccludedPresents, Lost, Simulated ? 1u : 0u, Polls, Interval (),
                                      Current != NULL && Current->Parked ? 1u : 0u } ;

  if (MainWindow == NULL)
    return ;
  for (size_t i = 0 ; i < PropertyCount ; i++)
    if (!PropertiesSet || values [i] != PropertyValues [i])
      SetPropA (MainWindow, PropertyNames [i], (HANDLE) (UINT_PTR) values [i]) ;
  memcpy (PropertyValues, values, sizeof (values)) ;
  PropertiesSet = true ;
}

////////////////////////////////////////////////////////////////////////////////////////
//
// The presenter
//
////////////////////////////////////////////////////////////////////////////////////////

// The shader: a triangle over the whole window; each window pixel takes the picture's pixel under it (point
// sampling, as the GDI path's stretching), composites it over the checkerboard (alpha is not premultiplied:
// colour * alpha + background * (1 - alpha), in linear light), rolls the highlights off towards the limit, and is
// given in scRGB (1.0 = 80 nits) at the SDR white level. Outside the picture the window is black, as with GDI. The
// selection being dragged is a dotted outline, white over dark and black over light.
const char ShaderSource [] =
  "cbuffer Frame : register(b0)\n"
  "{\n"
  "    float4 Dest;\n"
  "    float4 Image;\n"
  "    float4 Band;\n"
  "    float4 Tone;\n"
  "};\n"
  "Texture2D<float4> Picture : register(t0);\n"
  "\n"
  "float4 VertexMain(uint id : SV_VertexID) : SV_Position\n"
  "{\n"
  "    float2 t = float2((id << 1) & 2, id & 2);\n"
  "    return float4(t * float2(2, -2) + float2(-1, 1), 0, 1);\n"
  "}\n"
  "\n"
  "float3 Highlights(float3 v)\n"
  "{\n"
  "    float m = max(v.r, max(v.g, v.b));\n"
  "    if (Tone.y <= 0 || m <= 1)\n"
  "        return v;\n"
  "    float room = Tone.y - 1;\n"
  "    if (room <= 0)\n"
  "        return v / m;\n"
  "    return v * ((1 + room * tanh(min((m - 1) / room, 10))) / m);\n"
  "}\n"
  "\n"
  "float4 PixelMain(float4 pos : SV_Position) : SV_Target\n"
  "{\n"
  "    float2 p = (pos.xy - Dest.xy) * Image.xy / Dest.zw;\n"
  "    float3 v = 0;\n"
  "    if (p.x >= 0 && p.y >= 0 && p.x < Image.x && p.y < Image.y)\n"
  "    {\n"
  "        int2 i = int2(p);\n"
  "        float4 c = Picture.Load(int3(i, 0));\n"
  "        float back = ((i.x & 8) == (i.y & 8)) ? Tone.z : Tone.w;\n"
  "        v = Highlights(max(c.rgb * c.a + back * (1 - c.a), 0));\n"
  "    }\n"
  "    if (Image.z > 0)\n"
  "    {\n"
  "        float2 q = floor(pos.xy);\n"
  "        bool across = (q.y == Band.y || q.y == Band.w) && q.x >= Band.x && q.x <= Band.z;\n"
  "        bool down = (q.x == Band.x || q.x == Band.z) && q.y >= Band.y && q.y <= Band.w;\n"
  "        if ((across || down) && fmod(q.x + q.y, 2) < 1)\n"
  "            v = dot(v, float3(0.2126, 0.7152, 0.0722)) < 0.5 ? 1 : 0;\n"
  "    }\n"
  "    return float4(v * Tone.x, 1);\n"
  "}\n" ;

}

// the highlights roll-off as the shader does it, for the self-test: m is the brightest channel, in times white
double RollOff (double m, double limit)
{
  if (limit <= 0 || m <= 1)
    return (m) ;
  double room = limit - 1 ;
  if (room <= 0)
    return (1) ;
  return (1 + room * tanh (std::min ((m - 1) / room, 10.0))) ;
}

namespace
{

bool CompileShaders (void)
{
  if (VertexCode && PixelCode)
    return (true) ;
  ComPtr<ID3DBlob> errors ;
  if (FAILED (CompileShader (ShaderSource, sizeof (ShaderSource) - 1, "pvhdr", NULL, NULL, "VertexMain", "vs_4_0",
                             D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &VertexCode, &errors)))
    return (false) ;
  if (FAILED (CompileShader (ShaderSource, sizeof (ShaderSource) - 1, "pvhdr", NULL, NULL, "PixelMain", "ps_4_0",
                             D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &PixelCode, &errors)))
    return (false) ;
  return (true) ;
}

// a hardware device with the shaders and the constant buffer (no software rasteriser: GDI is the better fallback;
// the self-test, which tests the shader's arithmetic, may use one)
bool MakeDevice (Presenter *p, bool software = false)
{
  static const D3D_FEATURE_LEVEL levels [] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 } ;
  D3D_FEATURE_LEVEL level ;

  if (!LoadApi () || !CompileShaders ())
    return (false) ;
  HRESULT hr = CreateDevice (NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, levels, 4,
                             D3D11_SDK_VERSION, &p->Device, &level, &p->Context) ;
  if (hr == E_INVALIDARG)
    // a runtime without 11.1
    hr = CreateDevice (NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, levels + 1, 3,
                       D3D11_SDK_VERSION, &p->Device, &level, &p->Context) ;
  if (FAILED (hr) && software)
    hr = CreateDevice (NULL, D3D_DRIVER_TYPE_WARP, NULL, 0, levels + 1, 3, D3D11_SDK_VERSION, &p->Device, &level, &p->Context) ;
  if (FAILED (hr))
    return (false) ;
  if (FAILED (p->Device->CreateVertexShader (VertexCode->GetBufferPointer (), VertexCode->GetBufferSize (), NULL, &p->Vertex)) ||
      FAILED (p->Device->CreatePixelShader (PixelCode->GetBufferPointer (), PixelCode->GetBufferSize (), NULL, &p->Pixel)))
    return (false) ;
  D3D11_BUFFER_DESC bd ;
  memset (&bd, 0, sizeof (bd)) ;
  bd.ByteWidth = sizeof (Constants) ;
  bd.Usage = D3D11_USAGE_DYNAMIC ;
  bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER ;
  bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE ;
  return (SUCCEEDED (p->Device->CreateBuffer (&bd, NULL, &p->Buffer))) ;
}

// the picture's texture, created for its size, with what has changed since the last frame (all of it for a new
// picture or texture)
bool Upload (Presenter *p, const HdrPicture &picture)
{
  RECT changed ;

  if (!p->Texture || p->TextureWidth != picture.Width || p->TextureHeight != picture.Height)
  {
    p->TextureView.Reset () ;
    p->Texture.Reset () ;
    // 16384 pixels a side on feature level 11, 8192 on 10.x
    UINT side = p->Device->GetFeatureLevel () >= D3D_FEATURE_LEVEL_11_0 ? D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION : 8192 ;
    if (picture.Width > side || picture.Height > side)
      return (false) ;
    D3D11_TEXTURE2D_DESC td ;
    memset (&td, 0, sizeof (td)) ;
    td.Width = picture.Width ;
    td.Height = picture.Height ;
    td.MipLevels = 1 ;
    td.ArraySize = 1 ;
    td.Format = DXGI_FORMAT_R16G16B16A16_FLOAT ;
    td.SampleDesc.Count = 1 ;
    td.Usage = D3D11_USAGE_DEFAULT ;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE ;
    if (FAILED (p->Device->CreateTexture2D (&td, NULL, &p->Texture)) ||
        FAILED (p->Device->CreateShaderResourceView (p->Texture.Get (), NULL, &p->TextureView)))
    {
      p->Texture.Reset () ;
      return (false) ;
    }
    p->TextureWidth = picture.Width ;
    p->TextureHeight = picture.Height ;
    p->Uploaded = NULL ;
  }
  // what changed is taken before the pixels are read, so that a change made meanwhile comes again next time
  bool any = const_cast<HdrPicture &> (picture).TakeChanged (&changed) ;
  if (p->Uploaded != &picture)
  {
    SetRect (&changed, 0, 0, picture.Width, picture.Height) ;
    any = true ;
    p->Uploaded = &picture ;
  }
  if (any)
  {
    D3D11_BOX box = { UINT (changed.left), UINT (changed.top), 0, UINT (changed.right), UINT (changed.bottom), 1 } ;
    const unsigned short *source = picture.Pixels () + (size_t (changed.top) * picture.Width + changed.left) * 4 ;
    p->Context->UpdateSubresource (p->Texture.Get (), 0, &box, source, picture.Width * 8, 0) ;
  }
  return (true) ;
}

bool MakeTarget (Presenter *p)
{
  ComPtr<ID3D11Texture2D> back ;
  if (FAILED (p->Chain->GetBuffer (0, __uuidof (ID3D11Texture2D), (void **) &back)))
    return (false) ;
  return (SUCCEEDED (p->Device->CreateRenderTargetView (back.Get (), NULL, &p->Target))) ;
}

LRESULT CALLBACK ChildProc (HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
  PAINTSTRUCT           ps ;

  switch (message)
  {
    case WM_NCHITTEST :
         // the mouse goes through to the render window, which handles it as before
         return (HTTRANSPARENT) ;

    case WM_ERASEBKGND :
         return (1) ;

    case WM_PAINT :
         // the swap chain shows the picture; the render window draws it again when it needs to
         BeginPaint (hwnd, &ps) ;
         EndPaint (hwnd, &ps) ;
         return (0) ;
  }
  return (DefWindowProcW (hwnd, message, wParam, lParam)) ;
}

void Stop (void)
{
  Presenter *p = Current ;

  if (p == NULL)
    return ;
  Current = NULL ;
  if (p->Context)
  {
    p->Context->ClearState () ;
    p->Context->Flush () ;
  }
  p->Target.Reset () ;
  if (p->Waitable != NULL)
    CloseHandle (p->Waitable) ;
  // the swap chain before its window
  p->Chain.Reset () ;
  p->TextureView.Reset () ;
  p->Texture.Reset () ;
  p->Buffer.Reset () ;
  p->Pixel.Reset () ;
  p->Vertex.Reset () ;
  p->Factory.Reset () ;
  if (p->Context)
    p->Context->Flush () ;
  p->Context.Reset () ;
  p->Device.Reset () ;
  if (p->Child != NULL && IsWindow (p->Child))
    DestroyWindow (p->Child) ;
  // the render window paints with GDI again
  if (IsWindow (p->Parent))
    InvalidateRect (p->Parent, NULL, FALSE) ;
  delete p ;
  Released++ ;
  Properties () ;
}

// The child window over the render window's client area, with a device and a swap chain: 16-bit float, scRGB, flip
// model, two buffers, waitable, at most one frame queued. NULL if any of it fails.
Presenter *Start (HWND parent)
{
  static bool           registered ;
  RECT                  client ;

  if (!registered)
  {
    WNDCLASSEXW wc ;
    memset (&wc, 0, sizeof (wc)) ;
    wc.cbSize = sizeof (wc) ;
    wc.lpfnWndProc = ChildProc ;
    wc.hInstance = GetModuleHandleW (NULL) ;
    wc.lpszClassName = ChildClass ;
    if (RegisterClassExW (&wc) == 0)
      return (NULL) ;
    registered = true ;
  }
  Presenter *p = new Presenter ;
  p->Parent = parent ;
  p->Child = NULL ;
  p->Uploaded = NULL ;
  p->TextureWidth = p->TextureHeight = 0 ;
  p->ChainWidth = p->ChainHeight = 0 ;
  p->Waitable = NULL ;
  p->OccludedSince = 0 ;
  p->Occluded = false ;
  p->Parked = false ;
  p->Retested = false ;
  p->TestUseless = false ;
  Current = p ;
  Created++ ;
  // for test tools only (POVWIN_HDR_FAIL_STARTS)
  if (FailStarts > 0)
  {
    FailStarts-- ;
    Stop () ;
    return (NULL) ;
  }

  GetClientRect (parent, &client) ;
  UINT width = std::max (1L, client.right) ;
  UINT height = std::max (1L, client.bottom) ;
  ComPtr<IDXGIDevice> device ;
  ComPtr<IDXGIAdapter> adapter ;
  if (!MakeDevice (p) || FAILED (p->Device.As (&device)) || FAILED (device->GetAdapter (&adapter)) ||
      FAILED (adapter->GetParent (__uuidof (IDXGIFactory2), (void **) &p->Factory)))
  {
    Stop () ;
    return (NULL) ;
  }
  p->Child = CreateWindowExW (0, ChildClass, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, 0, width, height,
                              parent, NULL, GetModuleHandleW (NULL), NULL) ;
  if (p->Child == NULL)
  {
    Stop () ;
    return (NULL) ;
  }

  DXGI_SWAP_CHAIN_DESC1 d ;
  memset (&d, 0, sizeof (d)) ;
  d.Width = width ;
  d.Height = height ;
  d.Format = DXGI_FORMAT_R16G16B16A16_FLOAT ;
  d.SampleDesc.Count = 1 ;
  d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT ;
  d.BufferCount = 2 ;
  d.Scaling = DXGI_SCALING_STRETCH ;
  d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD ;
  d.AlphaMode = DXGI_ALPHA_MODE_IGNORE ;
  d.Flags = ChainFlags ;
  HRESULT hr = p->Factory->CreateSwapChainForHwnd (p->Device.Get (), p->Child, &d, NULL, NULL, &p->Chain) ;
  if (FAILED (hr))
  {
    // FLIP_DISCARD is Windows 10's; FLIP_SEQUENTIAL is all a flip model needs
    d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL ;
    hr = p->Factory->CreateSwapChainForHwnd (p->Device.Get (), p->Child, &d, NULL, NULL, &p->Chain) ;
  }
  if (FAILED (hr))
  {
    Stop () ;
    return (NULL) ;
  }
  p->Factory->MakeWindowAssociation (p->Child, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES) ;
  p->ChainWidth = width ;
  p->ChainHeight = height ;
  ComPtr<IDXGISwapChain2> chain2 ;
  if (SUCCEEDED (p->Chain.As (&chain2)))
  {
    chain2->SetMaximumFrameLatency (1) ;
    p->Waitable = chain2->GetFrameLatencyWaitableObject () ;
  }
  // 16-bit float is scRGB by default; said explicitly where the swap chain takes a colour space
  ComPtr<IDXGISwapChain3> chain3 ;
  UINT support = 0 ;
  if (SUCCEEDED (p->Chain.As (&chain3)) &&
      SUCCEEDED (chain3->CheckColorSpaceSupport (DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709, &support)) &&
      (support & DXGI_SWAP_CHAIN_COLOR_SPACE_SUPPORT_FLAG_PRESENT) != 0)
    chain3->SetColorSpace1 (DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709) ;
  if (!MakeTarget (p))
  {
    Stop () ;
    return (NULL) ;
  }
  Properties () ;
  return (p) ;
}

enum DrawResult { Drawn, Hidden, DeviceLost, DrawFailed } ;

DrawResult Draw (Presenter *p, const HdrPicture &picture, const HdrView &view)
{
  RECT                  client ;
  RECT                  child ;
  D3D11_MAPPED_SUBRESOURCE mapped ;

  // the child covers the client area; the swap chain follows its size
  GetClientRect (p->Parent, &client) ;
  GetWindowRect (p->Child, &child) ;
  MapWindowPoints (NULL, p->Parent, (POINT *) &child, 2) ;
  if (!EqualRect (&child, &client))
    SetWindowPos (p->Child, NULL, 0, 0, client.right, client.bottom, SWP_NOZORDER | SWP_NOACTIVATE) ;
  UINT width = std::max (1L, client.right) ;
  UINT height = std::max (1L, client.bottom) ;
  if (width != p->ChainWidth || height != p->ChainHeight)
  {
    p->Target.Reset () ;
    p->Context->ClearState () ;
    p->Context->Flush () ;
    HRESULT hr = p->Chain->ResizeBuffers (0, width, height, DXGI_FORMAT_UNKNOWN, ChainFlags) ;
    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET)
      return (DeviceLost) ;
    if (FAILED (hr) || !MakeTarget (p))
      return (DrawFailed) ;
    p->ChainWidth = width ;
    p->ChainHeight = height ;
  }
  if (!Upload (p, picture))
    return (DrawFailed) ;

  Constants c ;
  c.Dest [0] = (float) view.Left ;
  c.Dest [1] = (float) view.Top ;
  c.Dest [2] = (float) std::max (1, view.Width) ;
  c.Dest [3] = (float) std::max (1, view.Height) ;
  c.Image [0] = (float) picture.Width ;
  c.Image [1] = (float) picture.Height ;
  c.Image [2] = view.Band ? 1.0f : 0.0f ;
  c.Image [3] = 0.0f ;
  c.Band [0] = (float) std::min (view.BandRect.left, view.BandRect.right) ;
  c.Band [1] = (float) std::min (view.BandRect.top, view.BandRect.bottom) ;
  c.Band [2] = (float) std::max (view.BandRect.left, view.BandRect.right) ;
  c.Band [3] = (float) std::max (view.BandRect.top, view.BandRect.bottom) ;
  c.Tone [0] = Shown.White / 80.0f ;
  c.Tone [1] = EffectiveLimit (Shown) ;
  c.Tone [2] = CheckerLight ;
  c.Tone [3] = CheckerDark ;
  if (FAILED (p->Context->Map (p->Buffer.Get (), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
    return (DrawFailed) ;
  memcpy (mapped.pData, &c, sizeof (c)) ;
  p->Context->Unmap (p->Buffer.Get (), 0) ;

  // at most one frame queued: wait for the one before to be shown (a refresh at most; bounded, should a frame never
  // be shown)
  if (p->Waitable != NULL)
    WaitForSingleObjectEx (p->Waitable, 100, FALSE) ;

  ID3D11RenderTargetView *target = p->Target.Get () ;
  ID3D11ShaderResourceView *texture = p->TextureView.Get () ;
  ID3D11Buffer *buffer = p->Buffer.Get () ;
  D3D11_VIEWPORT viewport = { 0.0f, 0.0f, (float) width, (float) height, 0.0f, 1.0f } ;
  p->Context->OMSetRenderTargets (1, &target, NULL) ;
  p->Context->RSSetViewports (1, &viewport) ;
  p->Context->IASetPrimitiveTopology (D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST) ;
  p->Context->IASetInputLayout (NULL) ;
  p->Context->VSSetShader (p->Vertex.Get (), NULL, 0) ;
  p->Context->PSSetShader (p->Pixel.Get (), NULL, 0) ;
  p->Context->PSSetShaderResources (0, 1, &texture) ;
  p->Context->PSSetConstantBuffers (0, 1, &buffer) ;
  p->Context->Draw (3, 0) ;

  HRESULT hr = p->Chain->Present (1, 0) ;
  if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET)
    return (DeviceLost) ;
  if (FAILED (hr))
    return (DrawFailed) ;
  Presents++ ;
  if (hr == DXGI_STATUS_OCCLUDED)
  {
    OccludedPresents++ ;
    return (Hidden) ;
  }
  return (Drawn) ;
}

// whether the presenter is to show this render window's picture
bool Wanted (HWND window)
{
  // moved to another monitor since the monitors were last looked at: looked at now
  if (Shown.Handle != MonitorFromWindow (window, MONITOR_DEFAULTTONEAREST))
    HdrWatch (window) ;
  return (Mode == HdrAutomatic && !Failed && Shown.Hdr && IsUsable ()) ;
}

}

////////////////////////////////////////////////////////////////////////////////////////
//
// The rest of the program's calls
//
////////////////////////////////////////////////////////////////////////////////////////

void HdrInitialise (HWND mainWindow, UINT message)
{
  MainWindow = mainWindow ;
  NoticeMessage = message ;
  IsUsable () ;
}

void HdrShutdown (void)
{
  Stop () ;
  if (MainWindow != NULL)
    for (size_t i = 0 ; i < PropertyCount ; i++)
      RemovePropA (MainWindow, PropertyNames [i]) ;
  MainWindow = NULL ;
  VertexCode.Reset () ;
  PixelCode.Reset () ;
  InfoFactory.Reset () ;
}

// what failed, or was held back while presents went nowhere, is tried again
static void Retry (void)
{
  Failed = false ;
  if (Current != NULL)
    Current->Parked = Current->TestUseless = false ;
}

void HdrSettings (int mode, int limit)
{
  Mode = mode ;
  Limit = limit ;
  Retry () ;
  KeepFloats = Mode == HdrAutomatic && AnyHdr && IsUsable () ;
  Properties () ;
}

bool HdrKeepFloats (void)
{
  return (KeepFloats) ;
}

UINT HdrWatchInterval (void)
{
  return (Interval ()) ;
}

bool HdrWatch (HWND renderWindow)
{
  std::vector<Monitor>  monitors ;
  WindowState           now ;

  if (!IsUsable () || Mode != HdrAutomatic)
  {
    // nothing is looked at, and nothing is loaded
    bool changed = Shown.Hdr ;
    KeepFloats = false ;
    Shown.Hdr = false ;
    Properties () ;
    return (changed) ;
  }
  // a monitor in HDR mode: the float picture is kept (so that it can also be shown when the window moves there).
  // When DisplayConfig cannot be read for a moment, what it said last stands.
  bool read = ReadMonitors (&monitors) ;
  if (Simulated)
    AnyHdr = !SimulatedSdr ;
  else if (read)
  {
    AnyHdr = false ;
    for (size_t i = 0 ; i < monitors.size () ; i++)
      AnyHdr = AnyHdr || monitors [i].Hdr ;
  }
  KeepFloats = AnyHdr ;
  if (renderWindow == NULL)
  {
    Properties () ;
    return (false) ;
  }
  Polls++ ;

  now.Handle = MonitorFromWindow (renderWindow, MONITOR_DEFAULTTONEAREST) ;
  now.Hdr = false ;
  now.White = 80.0f ;
  now.Peak = 0.0f ;
  if (Simulated)
  {
    now.Hdr = !SimulatedSdr ;
    now.White = SimulatedSdr ? 80.0f : SimulatedWhite ;
    now.Peak = SimulatedSdr ? 0.0f : SimulatedPeak ;
  }
  else if (!read)
  {
    // what was read last stands; a monitor not read yet is taken not to be in HDR mode
    HMONITOR handle = now.Handle ;
    now = Shown ;
    if (handle != Shown.Handle)
    {
      now.Handle = handle ;
      now.Hdr = false ;
    }
  }
  else
  {
    std::wstring device = DeviceName (now.Handle) ;
    for (size_t i = 0 ; i < monitors.size () ; i++)
    {
      if (monitors [i].Device == device)
      {
        now.Hdr = monitors [i].Hdr ;
        now.White = monitors [i].White ;
      }
    }
    // only now is DXGI loaded: for a monitor in HDR mode, which DXGI must confirm, giving its peak
    bool hdr = false ;
    if (now.Hdr && !(ReadOutput (now.Handle, &hdr, &now.Peak) && hdr))
      now.Hdr = false ;
  }
  bool changed = now.Handle != Shown.Handle || now.Hdr != Shown.Hdr || fabs (now.White - Shown.White) > 0.5 ||
                 fabs (now.Peak - Shown.Peak) > 1.0 ;
  if (changed)
  {
    // On another monitor, or HDR switched on or off: whatever failed may work now. Not for a new white level or peak
    // alone: adaptive brightness changes the white level again and again, and each time a picture that cannot be
    // presented would be tried once more.
    bool other = now.Handle != Shown.Handle || now.Hdr != Shown.Hdr ;
    Shown = now ;
    if (other)
      Retry () ;
  }
  else if (HdrPresenting (renderWindow) && Current->Parked && !Current->TestUseless &&
           Current->Chain->Present (0, DXGI_PRESENT_TEST) != DXGI_STATUS_OCCLUDED)
  {
    // The window can be seen again (the screen unlocked): its picture is drawn and presented again. So it is for
    // any other answer than "hidden", a lost device among them: drawing deals with it (HdrPaint ()).
    changed = true ;
  }
  Properties () ;
  return (changed) ;
}

bool HdrWindowMoved (HWND renderWindow)
{
  // (where HDR cannot be used, a remote session for one, HdrWatch () looks at nothing and Shown.Handle stays as it is)
  if (Mode != HdrAutomatic || !IsUsable () || MonitorFromWindow (renderWindow, MONITOR_DEFAULTTONEAREST) == Shown.Handle)
    return (false) ;
  HdrWatch (renderWindow) ;
  return (true) ;
}

bool HdrPresenting (HWND renderWindow)
{
  return (Current != NULL && Current->Parent == renderWindow) ;
}

void HdrWindowSized (HWND renderWindow)
{
  RECT client ;

  if (!HdrPresenting (renderWindow) || IsIconic (renderWindow))
    return ;
  GetClientRect (renderWindow, &client) ;
  SetWindowPos (Current->Child, NULL, 0, 0, client.right, client.bottom, SWP_NOZORDER | SWP_NOACTIVATE) ;
}

void HdrWindowGone (HWND renderWindow)
{
  if (HdrPresenting (renderWindow))
    Stop () ;
}

// Presenting failed for this picture: GDI paints it, now and until a render starts or the monitors or a setting
// change (Retry())
static bool PaintWithGdi (HWND renderWindow, bool invalidate)
{
  Stop () ;
  Failed = true ;
  Properties () ;
  if (invalidate)
    InvalidateRect (renderWindow, NULL, FALSE) ;
  return (false) ;
}

bool HdrPaint (HWND renderWindow, const std::shared_ptr<HdrPicture>& picture, const HdrView& view)
{
  PAINTSTRUCT           ps ;

  if (picture == nullptr || !picture->Complete () || !Wanted (renderWindow))
  {
    if (HdrPresenting (renderWindow) || (Current != NULL && !IsWindow (Current->Parent)))
      Stop () ;
    return (false) ;
  }
  if (Current != NULL && Current->Parent != renderWindow)
    Stop () ;
  if (Current == NULL && Start (renderWindow) == NULL)
    return (PaintWithGdi (renderWindow, false)) ;
  BeginPaint (renderWindow, &ps) ;
  EndPaint (renderWindow, &ps) ;

  Presenter *p = Current ;
  if (p->Parked)
  {
    // Presents go nowhere (a locked screen): nothing is drawn while a test present says it would stay hidden. Any
    // other answer ends that: a present would be shown, or the device was lost meanwhile (a new driver, say), which
    // drawing finds out and deals with below.
    if (p->TestUseless || p->Chain->Present (0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED)
    {
      Properties () ;
      return (true) ;
    }
    p->Parked = false ;
    p->Retested = true ;
  }
  DrawResult result = Draw (p, *picture, view) ;
  if (result == DeviceLost)
  {
    // a new device, once; lost again, GDI
    Lost++ ;
    Stop () ;
    p = Start (renderWindow) ;
    result = p != NULL ? Draw (p, *picture, view) : DrawFailed ;
  }
  if (result == DeviceLost || result == DrawFailed)
    // GDI paints it now
    return (PaintWithGdi (renderWindow, true)) ;

  bool shown = result == Drawn ;
  if (result == Hidden)
  {
    // Windows shows nothing of a window that is minimised or hidden, nor of anything while the screen is locked.
    // A window that is visible and stays unshown for a second and a half is no longer drawn, until a test present
    // says it would be shown; if one said so and the presents still went nowhere, GDI paints it.
    bool visible = IsWindowVisible (renderWindow) && !IsIconic (renderWindow) ;
    if (!p->Occluded || !visible)
      p->OccludedSince = GetTickCount () ;
    p->Occluded = true ;
    if (p->Retested)
      p->TestUseless = true ;
    p->Retested = false ;
    if (Simulated)
      shown = true ;
    else if (visible && GetTickCount () - p->OccludedSince > 1500)
    {
      if (p->TestUseless)
        return (PaintWithGdi (renderWindow, true)) ;
      p->Parked = true ;
    }
  }
  else
    p->Occluded = p->Retested = p->TestUseless = false ;
  if (shown)
  {
    if (picture->Bright ())
      ShownBright = true ;
    if (!Engaged)
    {
      // the first picture shown in HDR: the main window says what it means, once
      Engaged = true ;
      if (MainWindow != NULL && NoticeMessage != 0)
        PostMessage (MainWindow, NoticeMessage, 0, 0) ;
    }
  }
  Properties () ;
  return (true) ;
}

void HdrRenderStarts (void)
{
  ShownBright = false ;
  Retry () ;
  Properties () ;
}

bool HdrShownBright (double *headroom)
{
  *headroom = Headroom (Shown) ;
  return (ShownBright) ;
}

////////////////////////////////////////////////////////////////////////////////////////
//
// The self-test (POVWIN_HDR_SELFTEST names its output file)
//
////////////////////////////////////////////////////////////////////////////////////////

namespace
{

float HalfToFloat (unsigned short h)
{
  unsigned s = (h >> 15) & 1 ;
  unsigned e = (h >> 10) & 31 ;
  unsigned m = h & 1023 ;
  float v = e == 0 ? ldexpf ((float) m, -24) : e == 31 ? (m ? std::numeric_limits<float>::quiet_NaN () : std::numeric_limits<float>::infinity ())
                                                   : ldexpf ((float) (m | 1024), (int) e - 25) ;
  return (s ? -v : v) ;
}

struct TestPixel
{
  const char    *Name ;
  float         In [4] ;
  bool          UseAlpha ;
} ;

}

bool HdrSelfTest (const char *path)
{
  FILE                  *f = fopen (path, "w") ;
  int                   failures = 0 ;
  int                   checks = 0 ;

  if (f == NULL)
    return (false) ;
  IsUsable () ;
  fprintf (f, "HDR self-test\n") ;
  fprintf (f, "usable %d (Windows 10 1709 or later, not remote), simulated %d, SM_REMOTESESSION %d\n", Usable,
           Simulated ? 1 : 0, GetSystemMetrics (SM_REMOTESESSION)) ;

  // what the monitors report
  std::vector<Monitor> monitors ;
  if (!ReadMonitors (&monitors))
    fprintf (f, "DISPLAY DisplayConfig could not be read (error %ld)\n", ConfigError) ;
  for (size_t i = 0 ; i < monitors.size () ; i++)
  {
    const Monitor &m = monitors [i] ;
    HMONITOR handle = NULL ;
    DEVMODEW dm ;
    memset (&dm, 0, sizeof (dm)) ;
    dm.dmSize = sizeof (dm) ;
    if (EnumDisplaySettingsW (m.Device.c_str (), ENUM_CURRENT_SETTINGS, &dm))
    {
      POINT centre = { dm.dmPosition.x + (LONG) dm.dmPelsWidth / 2, dm.dmPosition.y + (LONG) dm.dmPelsHeight / 2 } ;
      handle = MonitorFromPoint (centre, MONITOR_DEFAULTTONULL) ;
    }
    bool hdr = false ;
    float peak = 0.0f ;
    bool output = handle != NULL && ReadOutput (handle, &hdr, &peak) ;
    fprintf (f, "DISPLAY %ls: %lux%lu at %lu Hz; HDR capable %d, HDR mode %d (DisplayConfig); SDR white %.1f nits; "
                "DXGI output %s, PQ/BT.2020 %d, peak %.1f nits = %.2f times white\n",
             m.Device.c_str (), dm.dmPelsWidth, dm.dmPelsHeight, dm.dmDisplayFrequency, m.Capable ? 1 : 0, m.Hdr ? 1 : 0,
             m.White, output ? "found" : "not found", hdr ? 1 : 0, peak, peak / std::max (1.0f, m.White)) ;
  }

  // the pixels as kept
  const float nan = std::numeric_limits<float>::quiet_NaN () ;
  const float inf = std::numeric_limits<float>::infinity () ;
  const TestPixel pixels [] =
  {
    { "black",                { 0.0f, 0.0f, 0.0f, 1.0f },         true },
    { "grey 0.18",            { 0.18f, 0.18f, 0.18f, 1.0f },      true },
    { "grey 0.5",             { 0.5f, 0.5f, 0.5f, 1.0f },         true },
    { "white",                { 1.0f, 1.0f, 1.0f, 1.0f },         true },
    { "grey 1.25",            { 1.25f, 1.25f, 1.25f, 1.0f },      true },
    { "grey 1.5",             { 1.5f, 1.5f, 1.5f, 1.0f },         true },
    { "grey 2",               { 2.0f, 2.0f, 2.0f, 1.0f },         true },
    { "grey 3",               { 3.0f, 3.0f, 3.0f, 1.0f },         true },
    { "grey 4",               { 4.0f, 4.0f, 4.0f, 1.0f },         true },
    { "grey 6",               { 6.0f, 6.0f, 6.0f, 1.0f },         true },
    { "grey 8",               { 8.0f, 8.0f, 8.0f, 1.0f },         true },
    { "grey 16",              { 16.0f, 16.0f, 16.0f, 1.0f },      true },
    { "grey 100",             { 100.0f, 100.0f, 100.0f, 1.0f },   true },
    { "orange 4,1,0.25",      { 4.0f, 1.0f, 0.25f, 1.0f },        true },
    { "red 0.9,0.3,0.1",      { 0.9f, 0.3f, 0.1f, 1.0f },         true },
    { "negative -2,0.5,0.5",  { -2.0f, 0.5f, 0.5f, 1.0f },        true },
    { "grey 2 alpha 0.5",     { 2.0f, 2.0f, 2.0f, 0.5f },         true },   // pixels 16 to 23: the light shade
    { "huge alpha 0",         { 1e30f, 1e30f, 1e30f, 0.0f },      true },
    { "NaN colour",           { nan, nan, nan, 1.0f },            true },
    { "+inf colour",          { inf, inf, inf, 1.0f }, true },
    { "-inf colour",          { -inf, 0.5f, 0.5f, 1.0f },    true },
    { "NaN alpha",            { 0.5f, 0.5f, 0.5f, nan },          true },
    { "alpha 2",              { 0.5f, 0.5f, 0.5f, 2.0f },         true },
    { "no alpha channel 0.3", { 0.5f, 0.5f, 0.5f, 0.3f },         false },
    { "white alpha 0.25",     { 1.0f, 1.0f, 1.0f, 0.25f },        true },   // pixels 24 to 31: the dark shade
    { "grey 4 alpha 0.25",    { 4.0f, 4.0f, 4.0f, 0.25f },        true },
    { "NaN alpha 0",          { nan, nan, nan, 0.0f },            true },
    { "grey 0.5 alpha 0.5",   { 0.5f, 0.5f, 0.5f, 0.5f },         true },
  } ;
  const unsigned count = sizeof (pixels) / sizeof (pixels [0]) ;
  HdrPicture picture (count, 1) ;
  fprintf (f, "\nKEEP pixel: given (r g b a) -> kept (r g b a)\n") ;
  for (unsigned i = 0 ; i < count ; i++)
  {
    float kept [4] ;
    HdrPicture::Keep (pixels [i].In, pixels [i].UseAlpha, kept) ;
    picture.Put (i, 0, pixels [i].In, pixels [i].UseAlpha) ;
    bool finite = true ;
    for (int k = 0 ; k < 4 ; k++)
      finite = finite && std::isfinite (kept [k]) && kept [k] >= 0.0f && kept [k] <= HdrPicture::MaxValue ;
    checks++ ;
    if (!finite)
      failures++ ;
    fprintf (f, "KEEP %2u %-22s %g %g %g %g%s -> %g %g %g %g%s\n", i, pixels [i].Name, pixels [i].In [0], pixels [i].In [1],
             pixels [i].In [2], pixels [i].In [3], pixels [i].UseAlpha ? "" : " (no alpha channel)", kept [0], kept [1],
             kept [2], kept [3], finite ? "" : "  FAIL: not finite or out of range") ;
  }

  // the picture's bookkeeping
  {
    HdrPicture p (8, 4) ;
    RECT r ;
    float grey [4] = { 0.5f, 0.5f, 0.5f, 1.0f } ;
    float bright [4] = { 3.0f, 0.5f, 0.5f, 1.0f } ;
    float block [2 * 2 * 4] = { 0.1f, 0.1f, 0.1f, 1, 0.2f, 0.2f, 0.2f, 1, 0.3f, 0.3f, 0.3f, 1, 0.4f, 0.4f, 0.4f, 1 } ;
    bool ok = p.TakeChanged (&r) && r.left == 0 && r.top == 0 && r.right == 8 && r.bottom == 4 && !p.TakeChanged (&r) ;
    p.Put (3, 2, grey, true) ;
    ok = ok && p.TakeChanged (&r) && r.left == 3 && r.top == 2 && r.right == 4 && r.bottom == 3 && !p.Bright () ;
    p.PutBlock (6, 1, 7, 2, block, true) ;
    p.PutRectangle (1, 0, 2, 0, grey, true) ;
    ok = ok && p.TakeChanged (&r) && r.left == 1 && r.top == 0 && r.right == 8 && r.bottom == 3 &&
         p.Pixels () [(2 * 8 + 7) * 4] == HdrPicture::ToHalf (0.4f) ;
    p.PutRectangle (0, 3, 20, 20, bright, true) ;
    ok = ok && p.Bright () && p.TakeChanged (&r) && r.right == 8 && r.bottom == 4 ;
    p.Clear () ;
    ok = ok && !p.Bright () && p.Complete () && p.Pixels () [(3 * 8 + 7) * 4] == 0 ;
    p.SetIncomplete () ;
    ok = ok && !p.Complete () ;
    checks++ ;
    if (!ok)
      failures++ ;
    fprintf (f, "\nPICTURE changed rectangles, bright flag, clear, incomplete: %s\n", ok ? "ok" : "FAIL") ;
  }

  // the 16-bit floats: every value Keep() can give comes back within half a unit in the last place (2^-11 of the
  // value, or 2^-25 below the normal range), finite and never above the largest; the values a 16-bit float holds
  // exactly come back exactly
  {
    int bad = 0 ;
    double worst = 0 ;
    for (int i = 0 ; i <= 200000 ; i++)
    {
      float v = i == 200000 ? HdrPicture::MaxValue : (float) (1e-9 * pow (65504e9, i / 200000.0)) ;
      float back = HdrPicture::FromHalf (HdrPicture::ToHalf (v)) ;
      double error = fabs ((double) back - v) / std::max ((double) v, 6.103515625e-05) ;
      worst = std::max (worst, error) ;
      if (!std::isfinite (back) || back > HdrPicture::MaxValue || fabs ((double) back - v) > std::max (v * 4.8828125e-4, 2.98023224e-8) * 1.0000001)
        bad++ ;
    }
    for (unsigned h = 0 ; h <= 0x7bff ; h++)
      if (HdrPicture::ToHalf (HdrPicture::FromHalf ((unsigned short) h)) != h)
        bad++ ;
    checks++ ;
    if (bad != 0)
      failures++ ;
    fprintf (f, "HALF 200001 values from 1e-9 to 65504 and every 16-bit float from 0 to 65504 converted: %d wrong, largest "
                "error %.3g of the value%s\n", bad, worst, bad != 0 ? "  FAIL" : "") ;
  }

  // the sizes kept as floats
  {
    bool ok = HdrPicture::Fits (4096, 4096) && HdrPicture::Fits (16384, 1) && !HdrPicture::Fits (16385, 1) &&
              !HdrPicture::Fits (1, 16385) && !HdrPicture::Fits (0, 100) ;
#ifdef _WIN64
    ok = ok && HdrPicture::Fits (16384, 16384) && HdrPicture::Fits (7680, 4320) ;
#else
    ok = ok && !HdrPicture::Fits (16384, 16384) && !HdrPicture::Fits (7680, 4320) && !HdrPicture::Fits (4097, 4096) ;
#endif
    checks++ ;
    if (!ok)
      failures++ ;
    fprintf (f, "FITS at most %u pixels a side and %llu pixels (%s build): 4096x4096 %d, 7680x4320 %d, 16384x16384 %d, "
                "16385x1 %d: %s\n", HdrPicture::MaxSide, HdrPicture::MaxPixels, sizeof (void *) == 8 ? "64-bit" : "32-bit",
             HdrPicture::Fits (4096, 4096), HdrPicture::Fits (7680, 4320), HdrPicture::Fits (16384, 16384),
             HdrPicture::Fits (16385, 1), ok ? "ok" : "FAIL") ;
  }

  // the shader on a device of its own, drawn into a texture and read back: every kept pixel above at several white
  // levels and limits, against RollOff() and the composition done here
  Presenter p ;
  p.Uploaded = NULL ;
  p.TextureWidth = p.TextureHeight = 0 ;
  // (Windows 10 1709 or later; a remote session is fine for this)
  if (Usable <= 0 || !MakeDevice (&p, true))
  {
    fprintf (f, "\nSHADER no device: not tested\n") ;
    fprintf (f, "\nRESULT %d of %d checks failed\n", failures, checks) ;
    fclose (f) ;
    return (failures == 0) ;
  }
  {
    ComPtr<IDXGIDevice> device ;
    ComPtr<IDXGIAdapter> adapter ;
    DXGI_ADAPTER_DESC ad ;
    memset (&ad, 0, sizeof (ad)) ;
    if (SUCCEEDED (p.Device.As (&device)) && SUCCEEDED (device->GetAdapter (&adapter)))
      adapter->GetDesc (&ad) ;
    fprintf (f, "\nSHADER device on %ls, feature level %x\n", ad.Description, (unsigned) p.Device->GetFeatureLevel ()) ;
  }
  D3D11_TEXTURE2D_DESC td ;
  memset (&td, 0, sizeof (td)) ;
  td.Width = count * 2 ;                            // drawn at twice the size: point sampling, zoomed
  td.Height = 2 ;
  td.MipLevels = 1 ;
  td.ArraySize = 1 ;
  td.Format = DXGI_FORMAT_R16G16B16A16_FLOAT ;
  td.SampleDesc.Count = 1 ;
  td.Usage = D3D11_USAGE_DEFAULT ;
  td.BindFlags = D3D11_BIND_RENDER_TARGET ;
  ComPtr<ID3D11Texture2D> target ;
  ComPtr<ID3D11Texture2D> staging ;
  bool made = SUCCEEDED (p.Device->CreateTexture2D (&td, NULL, &target)) &&
              SUCCEEDED (p.Device->CreateRenderTargetView (target.Get (), NULL, &p.Target)) ;
  td.Usage = D3D11_USAGE_STAGING ;
  td.BindFlags = 0 ;
  td.CPUAccessFlags = D3D11_CPU_ACCESS_READ ;
  made = made && SUCCEEDED (p.Device->CreateTexture2D (&td, NULL, &staging)) && Upload (&p, picture) ;
  if (!made)
  {
    fprintf (f, "\nSHADER the textures could not be made: not tested\n") ;
    failures++ ;
    fprintf (f, "\nRESULT %d of %d checks failed\n", failures, checks) ;
    fclose (f) ;
    return (false) ;
  }
  static const float whites [] = { 80.0f, 200.0f, 424.0f } ;
  static const int limits [] = { 0, 8, 4, 2 } ;
  fprintf (f, "\nSHADER pixel, SDR white (nits), limit setting (0: the display's maximum, here a peak of 7.4 times white), "
              "the limit used; expected and shown in times white (brightest channel, r g b), and the scRGB value of the "
              "brightest channel\n") ;
  for (size_t w = 0 ; w < sizeof (whites) / sizeof (whites [0]) ; w++)
  {
    for (size_t l = 0 ; l < sizeof (limits) / sizeof (limits [0]) ; l++)
    {
      WindowState s = { NULL, true, whites [w], whites [w] * 7.4f } ;
      int oldLimit = Limit ;
      Limit = limits [l] ;
      float limit = EffectiveLimit (s) ;
      Limit = oldLimit ;
      Constants c ;
      float d [4] = { 0.0f, 0.0f, (float) count * 2, 2.0f } ;
      float image [4] = { (float) count, 1.0f, 0.0f, 0.0f } ;
      float band [4] = { 0, 0, 0, 0 } ;
      float tone [4] = { whites [w] / 80.0f, limit, CheckerLight, CheckerDark } ;
      memcpy (c.Dest, d, sizeof (d)) ;
      memcpy (c.Image, image, sizeof (image)) ;
      memcpy (c.Band, band, sizeof (band)) ;
      memcpy (c.Tone, tone, sizeof (tone)) ;
      D3D11_MAPPED_SUBRESOURCE mapped ;
      if (FAILED (p.Context->Map (p.Buffer.Get (), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
        break ;
      memcpy (mapped.pData, &c, sizeof (c)) ;
      p.Context->Unmap (p.Buffer.Get (), 0) ;
      ID3D11RenderTargetView *rt = p.Target.Get () ;
      ID3D11ShaderResourceView *tex = p.TextureView.Get () ;
      ID3D11Buffer *buffer = p.Buffer.Get () ;
      D3D11_VIEWPORT viewport = { 0.0f, 0.0f, (float) count * 2, 2.0f, 0.0f, 1.0f } ;
      p.Context->OMSetRenderTargets (1, &rt, NULL) ;
      p.Context->RSSetViewports (1, &viewport) ;
      p.Context->IASetPrimitiveTopology (D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST) ;
      p.Context->IASetInputLayout (NULL) ;
      p.Context->VSSetShader (p.Vertex.Get (), NULL, 0) ;
      p.Context->PSSetShader (p.Pixel.Get (), NULL, 0) ;
      p.Context->PSSetShaderResources (0, 1, &tex) ;
      p.Context->PSSetConstantBuffers (0, 1, &buffer) ;
      p.Context->Draw (3, 0) ;
      p.Context->CopyResource (staging.Get (), target.Get ()) ;
      if (FAILED (p.Context->Map (staging.Get (), 0, D3D11_MAP_READ, 0, &mapped)))
        break ;
      for (unsigned i = 0 ; i < count ; i++)
      {
        float kept [4] ;
        for (int k = 0 ; k < 4 ; k++)
          kept [k] = HdrPicture::FromHalf (picture.Pixels () [i * 4 + k]) ;
        float back = ((i & 8) == 0) ? CheckerLight : CheckerDark ;
        double v [3] ;
        double m = 0 ;
        for (int k = 0 ; k < 3 ; k++)
        {
          v [k] = std::max (0.0, (double) kept [k] * kept [3] + back * (1.0 - kept [3])) ;
          m = std::max (m, v [k]) ;
        }
        double factor = m > 0 ? RollOff (m, limit) / m : 1.0 ;
        double expected [3] = { v [0] * factor, v [1] * factor, v [2] * factor } ;
        double got [3] = { 0, 0, 0 } ;
        bool ok = true ;
        // the four window pixels the picture's pixel covers at twice its size must be the same
        for (int y = 0 ; y < 2 ; y++)
        {
          for (int x = 0 ; x < 2 ; x++)
          {
            const unsigned short *h = (const unsigned short *) ((const char *) mapped.pData + y * mapped.RowPitch) + (i * 2 + x) * 4 ;
            for (int k = 0 ; k < 3 ; k++)
            {
              double shown = HalfToFloat (h [k]) / (whites [w] / 80.0) ;
              if (x == 0 && y == 0)
                got [k] = shown ;
              else if (shown != got [k])
                ok = false ;
              if (!std::isfinite (shown))
                ok = false ;
            }
          }
        }
        double gm = std::max (got [0], std::max (got [1], got [2])) ;
        double em = std::max (expected [0], std::max (expected [1], expected [2])) ;
        for (int k = 0 ; k < 3 ; k++)
          if (fabs (got [k] - expected [k]) > 0.002 * fabs (expected [k]) + 0.002)
            ok = false ;
        if (gm > limit + 0.01)
          ok = false ;
        checks++ ;
        if (!ok)
          failures++ ;
        fprintf (f, "SHADER %2u %-22s white %5.1f limit %d (%5.2f): expected %7.4f (%.4f %.4f %.4f) shown %7.4f (%.4f %.4f %.4f) scRGB %8.4f%s\n",
                 i, pixels [i].Name, whites [w], limits [l], limit, em, expected [0], expected [1], expected [2], gm, got [0],
                 got [1], got [2], gm * whites [w] / 80.0, ok ? "" : "  FAIL") ;
      }
      p.Context->Unmap (staging.Get (), 0) ;
    }
  }
  p.Context->ClearState () ;
  p.Context->Flush () ;
  fprintf (f, "\nRESULT %d of %d checks failed\n", failures, checks) ;
  fclose (f) ;
  return (failures == 0) ;
}

}
