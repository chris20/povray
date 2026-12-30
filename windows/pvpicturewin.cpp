//******************************************************************************
///
/// @file windows/pvpicturewin.cpp
///
/// A picture file shown in the render window (Render > Open Picture): reading the
/// file, and the window. What needs no window is in pvpicture.cpp.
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
#include <windowsx.h>
#include <commdlg.h>

#include <algorithm>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "pvengine.h"
#include "pvdisplay.h"
#include "pvpicture.h"
#include "pvpicturewin.h"
#include "pvhdr.h"
#include "pvunderlaygui.h"
#include "resource.h"

#include "base/fileinputoutput.h"
#include "base/path.h"
#include "base/image/colourspace.h"
#include "base/image/image.h"

// this must be the last file included
#include "syspovdebug.h"

namespace povwin
{

extern int              renderwin_xoffset ;
extern int              renderwin_yoffset ;
extern bool             rendering ;
extern bool             rendersleep ;
extern HWND             main_window ;
extern HMENU            hPopupMenus ;
extern unsigned         screen_width ;
extern unsigned         screen_height ;

}

namespace pov_frontend
{

// The window of a picture file. It is the render window's display with another source: the pixels come from the file, at an
// exposure and a zoom, and there is no session behind it. A render that starts makes a window of its own (IsRender ()).
class WinPictureDisplay : public WinLegacyDisplay
{
  public:
    WinPictureDisplay (std::unique_ptr<PictureStore>& Picture, const std::wstring& Name) :
      WinLegacyDisplay (Picture->Width, Picture->Height, NULL, true),
      m_Picture (std::move (Picture)), m_Name (Name), m_Zoom (1.0), m_Exposure (0), m_Panning (false), m_PixelShown (false), m_Wheel (0)
    {
      m_Rendering = false ;
    }

    bool IsRender (void) const { return (false) ; }
    bool Open (const shared_ptr<Display>& Self) ;
    void Command (int id) ;

  protected:
    LRESULT WindowProc (UINT message, WPARAM wParam, LPARAM lParam) ;
    unsigned ShownWidth (void) { return (ZoomedSize (GetWidth (), m_Zoom)) ; }
    unsigned ShownHeight (void) { return (ZoomedSize (GetHeight (), m_Zoom)) ; }

  private:
    void Draw (void) ;
    void Title (void) ;
    void SetTitle (const std::wstring& Text) ;
    void SetZoom (double Zoom, const POINT *At) ;
    void SetExposure (int HalfStops) ;
    void ScrollTo (int x, int y) ;
    double ScreenZoom (void) ;
    double ZoomNow (void) ;
    bool PixelAt (int x, int y, unsigned *px, unsigned *py) ;
    void ContextMenu (POINT pt) ;

    std::unique_ptr<PictureStore> m_Picture ;
    std::wstring          m_Name ;
    double                m_Zoom ;
    int                   m_Exposure ;                    // in half stops
    bool                  m_Panning ;                     // the picture is being dragged in the window
    POINT                 m_PanFrom ;
    POINT                 m_PanOffset ;
    bool                  m_PixelShown ;                  // the title shows the pixel under the mouse
    int                   m_Wheel ;                       // the turns of the wheel that have not made a zoom step yet
} ;

// the picture at the present exposure: into the bitmap, and as floats while a monitor is in HDR mode
void WinPictureDisplay::Draw (void)
{
  std::vector<unsigned char> table ;
  std::vector<unsigned char> bytes ((size_t) GetWidth () * 3) ;
  std::vector<float>    floats ((size_t) GetWidth () * 4) ;
  const double          factor = ExposureFactor (m_Exposure) ;

  ExposureTable (factor, &table) ;
  ClearFloats () ;
  for (unsigned y = 0 ; y < GetHeight () ; y++)
  {
    m_Picture->ByteRow (y, table, &bytes [0]) ;
    PutRow (y, &bytes [0]) ;
    if (m_Floats != nullptr)
    {
      m_Picture->FloatRow (y, factor, &floats [0]) ;
      m_Floats->PutBlock (0, y, GetWidth () - 1, y, &floats [0], m_Picture->HasAlpha ()) ;
    }
  }
  Drawn () ;
  InvalidatePixelBlock (0, 0, GetWidth () - 1, GetHeight () - 1) ;
  if (m_Handle != NULL)
    InvalidateRect (m_Handle, NULL, false) ;
  UnderlayPictureReplaced () ;
}

// the zoom that shows the whole picture, with the room at the edges of the screen that CreateRenderWindow () leaves
double WinPictureDisplay::ScreenZoom (void)
{
  MONITORINFO           info = { sizeof (info) } ;
  RECT                  frame = { 0, 0, 0, 0 } ;

  GetMonitorInfo (MonitorFromWindow (m_Handle != NULL ? m_Handle : main_window, MONITOR_DEFAULTTONEAREST), &info) ;
  AdjustWindowRectEx (&frame, WS_OVERLAPPEDWINDOW, false, 0) ;
  return (FitZoom (GetWidth (), GetHeight (),
                   std::min ((int) (info.rcWork.right - info.rcWork.left), (int) screen_width) - 64 - (frame.right - frame.left),
                   std::min ((int) (info.rcWork.bottom - info.rcWork.top), (int) screen_height) - 48 - (frame.bottom - frame.top))) ;
}

// the UI thread: makes the window and shows the picture in it, in place of the last render
bool WinPictureDisplay::Open (const shared_ptr<Display>& Self)
{
  m_Zoom = ScreenZoom () ;
  m_Initialised = true ;
  RenderPlacementPending () ;                       // beside the main window, if the settings put a render's there
  if (!CreateRenderWindow ())
    return (false) ;
  BecomeRenderWindow (Self) ;
  Draw () ;
  Title () ;
  Show () ;
  return (true) ;
}

double WinPictureDisplay::ZoomNow (void)
{
  RECT                  rect ;

  if (m_Handle == NULL || !IsZoomed (m_Handle) || !GetClientRect (m_Handle, &rect) || rect.right <= 0 || rect.bottom <= 0)
    return (m_Zoom) ;
  return (std::min ((double) rect.right / GetWidth (), (double) rect.bottom / GetHeight ())) ;
}

void WinPictureDisplay::Title (void)
{
  m_PixelShown = false ;
  SetTitle (PictureTitle (m_Name, GetWidth (), GetHeight (), ZoomNow (), m_Exposure)) ;
}

// The window belongs to a class of the code page, and SetWindowTextW () would turn the characters that the code page lacks
// into question marks on the way to the window's procedure. DefWindowProcW () keeps the title as it is given.
void WinPictureDisplay::SetTitle (const std::wstring& Text)
{
  if (m_Handle != NULL)
    DefWindowProcW (m_Handle, WM_SETTEXT, 0, (LPARAM) Text.c_str ()) ;
}

// the window scrolled to this place of the shown picture, or as near to it as there is something to show
void WinPictureDisplay::ScrollTo (int x, int y)
{
  RECT                  rect ;

  GetClientRect (m_Handle, &rect) ;
  renderwin_xoffset = std::max (0, std::min (x, (int) ShownWidth () - (int) rect.right)) ;
  renderwin_yoffset = std::max (0, std::min (y, (int) ShownHeight () - (int) rect.bottom)) ;
  SetScrollPos (m_Handle, SB_HORZ, renderwin_xoffset, true) ;
  SetScrollPos (m_Handle, SB_VERT, renderwin_yoffset, true) ;
  InvalidateRect (m_Handle, NULL, false) ;
}

// another zoom: the window as large as the picture then is, as long as the screen has room. What was at the point At of the
// window stays there (NULL: what was in its middle is in its middle again). A maximized window goes back to its size first.
void WinPictureDisplay::SetZoom (double Zoom, const POINT *At)
{
  MONITORINFO           info = { sizeof (info) } ;
  RECT                  rect ;
  RECT                  frame ;
  const double          before = m_Zoom ;
  const int             xoffset = renderwin_xoffset ;
  const int             yoffset = renderwin_yoffset ;

  if (IsZoomed (m_Handle))
    ShowWindow (m_Handle, SW_RESTORE) ;
  GetClientRect (m_Handle, &rect) ;
  const POINT from = { At != NULL ? At->x : rect.right / 2, At != NULL ? At->y : rect.bottom / 2 } ;
  m_Zoom = Zoom ;

  SetRect (&frame, 0, 0, ShownWidth (), ShownHeight ()) ;
  AdjustWindowRectEx (&frame, WS_OVERLAPPEDWINDOW, false, 0) ;
  m_MaxWidth = frame.right - frame.left ;
  m_MaxHeight = frame.bottom - frame.top ;
  GetMonitorInfo (MonitorFromWindow (m_Handle, MONITOR_DEFAULTTONEAREST), &info) ;
  int width = std::min ((int) m_MaxWidth, (int) (info.rcWork.right - info.rcWork.left)) ;
  int height = std::min ((int) m_MaxHeight, (int) (info.rcWork.bottom - info.rcWork.top)) ;
  GetWindowRect (m_Handle, &rect) ;
  int left = std::max ((int) info.rcWork.left, std::min ((int) rect.left, (int) info.rcWork.right - width)) ;
  int top = std::max ((int) info.rcWork.top, std::min ((int) rect.top, (int) info.rcWork.bottom - height)) ;
  SetWindowPos (m_Handle, NULL, left, top, width, height, SWP_NOZORDER | SWP_NOACTIVATE) ;

  // the scroll bars follow, also when the window has kept its size
  GetClientRect (m_Handle, &rect) ;
  SendMessage (m_Handle, WM_SIZE, SIZE_RESTORED, MAKELPARAM (rect.right, rect.bottom)) ;
  ScrollTo (KeepPoint (xoffset, from.x, before, Zoom, At != NULL ? from.x : rect.right / 2),
            KeepPoint (yoffset, from.y, before, Zoom, At != NULL ? from.y : rect.bottom / 2)) ;
  Title () ;
}

void WinPictureDisplay::SetExposure (int HalfStops)
{
  if (HalfStops == m_Exposure)
    return ;
  m_Exposure = HalfStops ;
  Draw () ;
  Title () ;
}

// the pixel of the picture that is at this place of the window; false beside the picture
bool WinPictureDisplay::PixelAt (int x, int y, unsigned *px, unsigned *py)
{
  RECT                  rect ;
  double                zoom = ZoomNow () ;
  int                   left = -renderwin_xoffset ;
  int                   top = -renderwin_yoffset ;

  if (IsZoomed (m_Handle))
  {
    GetClientRect (m_Handle, &rect) ;
    left = (rect.right - (int) (GetWidth () * zoom)) / 2 ;
    top = (rect.bottom - (int) (GetHeight () * zoom)) / 2 ;
  }
  double fx = (x - left + 0.5) / zoom ;
  double fy = (y - top + 0.5) / zoom ;
  if (fx < 0 || fy < 0 || fx >= GetWidth () || fy >= GetHeight ())
    return (false) ;
  *px = (unsigned) fx ;
  *py = (unsigned) fy ;
  return (true) ;
}

void WinPictureDisplay::Command (int id)
{
  if (m_Handle == NULL)
    return ;
  switch (id)
  {
    case CM_PICTUREBRIGHTER :
         SetExposure (NextExposure (m_Exposure, 1)) ;
         break ;

    case CM_PICTUREDARKER :
         SetExposure (NextExposure (m_Exposure, -1)) ;
         break ;

    case CM_PICTUREEXPOSURE0 :
         SetExposure (0) ;
         break ;

    case CM_PICTUREZOOMIN :
    case CM_PICTUREZOOMOUT :
         {
           double zoom = NextZoom (ZoomNow (), id == CM_PICTUREZOOMIN) ;
           if (zoom != ZoomNow ())
             SetZoom (zoom, NULL) ;
         }
         break ;

    case CM_PICTUREACTUALSIZE :
         SetZoom (1.0, NULL) ;
         break ;

    case CM_PICTUREFIT :
         SetZoom (ScreenZoom (), NULL) ;
         break ;
  }
}

// the HDR Display sub-menu of the render window's right-click menu, with its ticks as they are
static HMENU HdrMenu (void)
{
  HMENU                 menu = GetSubMenu (hPopupMenus, 1) ;

  for (int i = GetMenuItemCount (menu) - 1 ; i >= 0 ; i--)
    if (GetSubMenu (menu, i) != NULL && GetMenuItemID (GetSubMenu (menu, i), 0) == CM_RENDERHDRAUTO)
      return (GetSubMenu (menu, i)) ;
  return (NULL) ;
}

void WinPictureDisplay::ContextMenu (POINT pt)
{
  HMENU                 menu = CreatePopupMenu () ;
  HMENU                 hdr = HdrMenu () ;

  if (menu == NULL)
    return ;
  AppendMenu (menu, MF_STRING, CM_OPENPICTURE, "&Open Picture ...") ;
  AppendMenu (menu, MF_SEPARATOR, 0, NULL) ;
  AppendMenu (menu, MF_STRING | (m_Exposure >= ExposureLimit ? MF_GRAYED : 0), CM_PICTUREBRIGHTER, "&Brighter\tE") ;
  AppendMenu (menu, MF_STRING | (m_Exposure <= -ExposureLimit ? MF_GRAYED : 0), CM_PICTUREDARKER, "&Darker\tShift+E") ;
  AppendMenu (menu, MF_STRING | (m_Exposure == 0 ? MF_GRAYED : 0), CM_PICTUREEXPOSURE0, "Brightness as in the &File") ;
  AppendMenu (menu, MF_SEPARATOR, 0, NULL) ;
  AppendMenu (menu, MF_STRING, CM_PICTUREZOOMIN, "Zoom &In\tCtrl++") ;
  AppendMenu (menu, MF_STRING, CM_PICTUREZOOMOUT, "Zoom Ou&t\tCtrl+-") ;
  AppendMenu (menu, MF_STRING, CM_PICTUREACTUALSIZE, "&Actual Size\tCtrl+0") ;
  AppendMenu (menu, MF_STRING, CM_PICTUREFIT, "Fit to the &Screen") ;
  AppendMenu (menu, MF_SEPARATOR, 0, NULL) ;
  const int position = GetMenuItemCount (menu) ;
  if (hdr != NULL)
    AppendMenu (menu, MF_POPUP, (UINT_PTR) hdr, "&HDR Display") ;
  AppendMenu (menu, MF_STRING, CM_RENDERCLOSE, "&Close") ;
  ClientToScreen (m_Handle, &pt) ;
  TrackPopupMenu (menu, TPM_LEFTALIGN | TPM_RIGHTBUTTON, pt.x, pt.y, 0, main_window, NULL) ;
  if (hdr != NULL)
    RemoveMenu (menu, position, MF_BYPOSITION) ;    // it belongs to the other menu, and must not go with this one
  DestroyMenu (menu) ;
}

LRESULT WinPictureDisplay::WindowProc (UINT message, WPARAM wParam, LPARAM lParam)
{
  RECT                  rect ;
  POINT                 pt = { GET_X_LPARAM (lParam), GET_Y_LPARAM (lParam) } ;
  unsigned              x ;
  unsigned              y ;
  float                 pixel [4] ;

  switch (message)
  {
    case WM_LBUTTONDOWN :
         // the drag that selects an area of a render moves the picture in its window: there is nothing to render here
         if (RenderwinDragSelects == ((wParam & MK_SHIFT) != 0))
           break ;
         m_Panning = true ;
         m_PanFrom = pt ;
         m_PanOffset.x = renderwin_xoffset ;
         m_PanOffset.y = renderwin_yoffset ;
         SetCapture (m_Handle) ;
         return (0) ;

    case WM_MOUSEMOVE :
         if (m_Panning)
         {
           if (!IsZoomed (m_Handle))
             ScrollTo (m_PanOffset.x - (pt.x - m_PanFrom.x), m_PanOffset.y - (pt.y - m_PanFrom.y)) ;
           return (0) ;
         }
         if (GetCapture () == m_Handle)
           break ;                                  // a drag that moves the window
         if (PixelAt (pt.x, pt.y, &x, &y))
         {
           TRACKMOUSEEVENT track = { sizeof (track), TME_LEAVE, m_Handle, 0 } ;
           TrackMouseEvent (&track) ;
           m_Picture->Get (x, y, pixel) ;
           SetTitle (m_Name + L" - " + PixelTitle (x, y, pixel, m_Picture->HasAlpha ())) ;
           m_PixelShown = true ;
         }
         else if (m_PixelShown)
           Title () ;
         return (0) ;

    case WM_MOUSELEAVE :
         if (m_PixelShown)
           Title () ;
         return (0) ;

    case WM_LBUTTONUP :
         if (!m_Panning)
           break ;
         m_Panning = false ;
         ReleaseCapture () ;
         return (0) ;

    case WM_CAPTURECHANGED :
         m_Panning = false ;
         break ;

    case WM_SETCURSOR :
         if (LOWORD (lParam) != HTCLIENT)
           break ;
         SetCursor (LoadCursor (NULL, RenderwinDragSelects != (GetKeyState (VK_SHIFT) < 0) ? IDC_SIZEALL : IDC_ARROW)) ;
         return (TRUE) ;

    case WM_KEYUP :
         if (wParam == VK_SHIFT)
           return (0) ;
         break ;

    case WM_KEYDOWN :
         if (GetKeyState (VK_CONTROL) < 0)
         {
           if (wParam == VK_OEM_PLUS || wParam == VK_ADD)
             Command (CM_PICTUREZOOMIN) ;
           else if (wParam == VK_OEM_MINUS || wParam == VK_SUBTRACT)
             Command (CM_PICTUREZOOMOUT) ;
           else if (wParam == '0' || wParam == VK_NUMPAD0)
             Command (CM_PICTUREACTUALSIZE) ;
           else
             break ;
           return (0) ;
         }
         switch (wParam)
         {
           case 'E' :
                Command (GetKeyState (VK_SHIFT) < 0 ? CM_PICTUREDARKER : CM_PICTUREBRIGHTER) ;
                return (0) ;

           case VK_LEFT :
           case VK_RIGHT :
           case VK_UP :
           case VK_DOWN :
                GetClientRect (m_Handle, &rect) ;
                ScrollTo (renderwin_xoffset + (wParam == VK_RIGHT ? rect.right / 8 : wParam == VK_LEFT ? -rect.right / 8 : 0),
                          renderwin_yoffset + (wParam == VK_DOWN ? rect.bottom / 8 : wParam == VK_UP ? -rect.bottom / 8 : 0)) ;
                return (0) ;

           case VK_SHIFT :
                return (0) ;
         }
         break ;

    case WM_CHAR :
         // (any other character gives the focus to the editor, as in a render's window)
         if (wParam == 'e' || wParam == 'E')
           return (0) ;
         break ;

    case WM_MOUSEWHEEL :
         {
           int turns = GET_WHEEL_DELTA_WPARAM (wParam) ;
           if (turns == 0)
             return (0) ;
           if ((GET_KEYSTATE_WPARAM (wParam) & MK_CONTROL) != 0)
           {
             // a touchpad reports many small turns: a step for each whole one
             m_Wheel = (m_Wheel > 0) == (turns > 0) ? m_Wheel + turns : turns ;
             if (abs (m_Wheel) < WHEEL_DELTA)
               return (0) ;
             m_Wheel = 0 ;
             double zoom = NextZoom (ZoomNow (), turns > 0) ;
             ScreenToClient (m_Handle, &pt) ;
             if (zoom != ZoomNow ())
               SetZoom (zoom, IsZoomed (m_Handle) ? NULL : &pt) ;
           }
           else if (!IsZoomed (m_Handle))
           {
             GetClientRect (m_Handle, &rect) ;
             if ((GET_KEYSTATE_WPARAM (wParam) & MK_SHIFT) != 0)
               ScrollTo (renderwin_xoffset - turns * rect.right / (8 * WHEEL_DELTA), renderwin_yoffset) ;
             else
               ScrollTo (renderwin_xoffset, renderwin_yoffset - turns * rect.bottom / (8 * WHEEL_DELTA)) ;
           }
         }
         return (0) ;

    case WM_RBUTTONDOWN :
         ContextMenu (pt) ;
         return (0) ;

    case WM_SIZE :
         {
           LRESULT result = WinLegacyDisplay::WindowProc (message, wParam, lParam) ;
           if (wParam != SIZE_MINIMIZED && m_Picture != nullptr)
             Title () ;                             // maximized, the zoom is another
           return (result) ;
         }

    case WM_TIMER :
         {
           LRESULT result = WinLegacyDisplay::WindowProc (message, wParam, lParam) ;
           // HDR has been switched on since the picture was drawn: it can be shown at once, it is all here
           if (HdrKeepFloats () && m_Floats == nullptr && !m_Depth8Bit)
             Draw () ;
           return (result) ;
         }
  }
  return (WinLegacyDisplay::WindowProc (message, wParam, lParam)) ;
}

}

namespace povwin
{

using pov_frontend::WinPictureDisplay ;

static std::wstring FromAnsi (const char *s)
{
  int                   n = MultiByteToWideChar (CP_ACP, 0, s, -1, NULL, 0) ;
  std::vector<wchar_t>  w (n > 0 ? n : 1) ;

  MultiByteToWideChar (CP_ACP, 0, s, -1, &w [0], n) ;
  return (std::wstring (&w [0])) ;
}

static void PictureError (HWND Owner, const std::wstring& Name, const std::wstring& Why)
{
  MessageBoxW (Owner, (L"\"" + Name + L"\" cannot be shown.\n\n" + Why).c_str (), L"POV-Ray - Open Picture", MB_OK | MB_ICONEXCLAMATION) ;
}

// the file's pixels, read by the program's own readers; empty with the reason in Why when it cannot be read
static std::unique_ptr<PictureStore> ReadPicture (const wchar_t *Path, std::wstring *Why)
{
  std::unique_ptr<PictureStore> picture ;
  PictureHeader         header ;
  MEMORYSTATUSEX        memory = { sizeof (memory) } ;
  wchar_t               str [300] ;

  std::ifstream file (Path, std::ios::in | std::ios::binary) ;
  if (!file)
  {
    *Why = L"The file cannot be opened." ;
    return (picture) ;
  }
  bool known = ReadPictureHeader (file, &header) ;
  file.clear () ;
  file.seekg (0, std::ios::end) ;
  unsigned long long bytes = (unsigned long long) (long long) file.tellg () ;
  file.seekg (0) ;
  if (!known)
  {
    *Why = header.Kind == pkUnknown ? L"It is neither an OpenEXR nor a Radiance HDR nor a PNG file." : L"The start of the file is damaged." ;
    return (picture) ;
  }
  GlobalMemoryStatusEx (&memory) ;
  switch (CheckPicture (header, bytes, memory.ullAvailPhys))
  {
    case ppNone :
         break ;

    case ppNoPixels :
         *Why = L"It has no pixels." ;
         return (picture) ;

    case ppCutShort :
         *Why = L"The file is much too short for the size it says it has. It is probably damaged." ;
         return (picture) ;

    case ppTooLarge :
         swprintf_s (str, L"It says that it is %llu x %llu pixels. The window shows pictures of up to %u pixels a side.",
                     header.Width, header.Height, HdrPicture::MaxSide) ;
         *Why = str ;
         return (picture) ;

    case ppTooLittleMemory :
         swprintf_s (str, L"There is not enough free memory for %llu x %llu pixels.", header.Width, header.Height) ;
         *Why = str ;
         return (picture) ;
  }

  try
  {
    // read into memory here: the program's own file streams take only names that the code page has
    std::vector<unsigned char> data ((size_t) bytes) ;
    if (!file.read ((char *) &data [0], (std::streamsize) bytes))
    {
      *Why = L"The file cannot be read." ;
      return (picture) ;
    }
    pov_base::IMemStream in (&data [0], data.size (), pov_base::UCS2String (Path, Path + wcslen (Path))) ;
    pov_base::Image::ReadOptions options ;
    if (header.Kind == pkPng)
    {
      // a PNG file's values are encoded, in the way it says or else as sRGB; those of the other two are light as it is
      options.gammacorrect = true ;
      options.defaultGamma = pov_base::SRGBGammaCurve::Get () ;
    }
    std::unique_ptr<pov_base::Image> image (pov_base::Image::Read (header.Kind == pkOpenExr ? pov_base::Image::EXR :
                                                                   header.Kind == pkRadiance ? pov_base::Image::HDR : pov_base::Image::PNG, &in, options)) ;
    if (image == nullptr || image->GetWidth () != header.Width || image->GetHeight () != header.Height)
    {
      *Why = L"The file is damaged." ;
      return (picture) ;
    }
    picture.reset (new PictureStore (image->GetWidth (), image->GetHeight ())) ;
    const bool premultiplied = image->IsPremultiplied () ;
    for (unsigned y = 0 ; y < picture->Height ; y++)
    {
      for (unsigned x = 0 ; x < picture->Width ; x++)
      {
        float r ;
        float g ;
        float b ;
        float a ;
        image->GetRGBAValue (x, y, r, g, b, a) ;
        picture->Put (x, y, r, g, b, a, premultiplied) ;
      }
    }
  }
  catch (std::bad_alloc&)
  {
    picture.reset () ;
    *Why = L"There is not enough free memory for it." ;
  }
  catch (std::exception& e)
  {
    picture.reset () ;
    *Why = L"Its reader says: " + FromAnsi (e.what ()) ;
  }
  return (picture) ;
}

bool ShowPictureFile (const wchar_t *Path, HWND Owner)
{
  const wchar_t         *slash = wcsrchr (Path, L'\\') ;
  const std::wstring    name (slash != NULL ? slash + 1 : Path) ;
  std::wstring          why ;

  if (rendering)
  {
    PictureError (Owner, name, rendersleep ? L"A render is paused. Resume or stop it first." : L"A render is running. Stop it, or wait until it has ended.") ;
    return (false) ;
  }
  HCURSOR before = SetCursor (LoadCursor (NULL, IDC_WAIT)) ;
  std::unique_ptr<PictureStore> picture = ReadPicture (Path, &why) ;
  if (picture == nullptr)
  {
    SetCursor (before) ;
    PictureError (Owner, name, why) ;
    return (false) ;
  }

  // the window of the last render (or of the last picture) goes. The session keeps a render's display until the next
  // render starts: so it is closed, not only let go.
  if (pov_frontend::GetRenderWindow () != NULL)
    pov_frontend::GetRenderWindow ()->Close () ;
  bool shown = false ;
  try
  {
    WinPictureDisplay *window = new WinPictureDisplay (picture, name) ;
    shared_ptr<pov_frontend::Display> display (window) ;
    shown = window->Open (display) ;
  }
  catch (std::exception&)
  {
  }
  SetCursor (before) ;
  if (!shown)
    PictureError (Owner, name, L"There is not enough free memory for its window.") ;
  return (shown) ;
}

bool IsPictureFile (const char *Name)
{
  const char            *dot = strrchr (Name, '.') ;

  return (dot != NULL && (_stricmp (dot, ".exr") == 0 || _stricmp (dot, ".hdr") == 0 || _stricmp (dot, ".png") == 0)) ;
}

void PictureCommand (int id)
{
  if (id == CM_OPENPICTURE)
  {
    static wchar_t        path [1024] ;               // the last one chosen: the dialog opens in its folder
    OPENFILENAMEW         ofn = { sizeof (ofn) } ;

    ofn.hwndOwner = main_window ;
    ofn.lpstrFilter = L"Pictures (*.exr; *.hdr; *.png)\0*.exr;*.hdr;*.png\0OpenEXR (*.exr)\0*.exr\0Radiance HDR (*.hdr)\0*.hdr\0PNG (*.png)\0*.png\0All Files (*.*)\0*.*\0" ;
    ofn.lpstrFile = path ;
    ofn.nMaxFile = sizeof (path) / sizeof (path [0]) ;
    ofn.lpstrTitle = L"Open Picture" ;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_EXPLORER ;
    if (GetOpenFileNameW (&ofn))
      ShowPictureFile (path, main_window) ;
    return ;
  }
  WinPictureDisplay *window = dynamic_cast<WinPictureDisplay *> (pov_frontend::GetRenderWindow ()) ;
  if (window != NULL)
    window->Command (id) ;
}

}
