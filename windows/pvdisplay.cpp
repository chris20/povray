//******************************************************************************
///
/// @file windows/pvdisplay.cpp
///
/// @todo   What's in here?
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

#define POVWIN_FILE
#define DECLARE_TABLES

#include <windows.h>

#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>

#include <mutex>
#include <new>
#include <string>
#include <vector>

#include "pvengine.h"
#include "pvfrontend.h"
#include "pvdisplay.h"
#include "resource.h"
#include "pvedit.h"
#include "pvguiext.h"
#include "pvdialog.h"
#include "renderpos.h"
#include "pvunderlaygui.h"
#include "pvdpi.h"
#include "pvcommands.h"

#ifdef RTR_SUPPORT
  #include "rtrsupport.h"
#endif

// this must be the last file included
#include "syspovdebug.h"

#ifndef WM_GETDPISCALEDSIZE
#define WM_GETDPISCALEDSIZE 0x02E4                  // (Windows 10, 1703)
#endif

#ifndef MAX
    #define MAX(a,b) ((a>b)?a:b)
#endif
#ifndef MIN
    #define MIN(a,b) ((a>b)?b:a)
#endif

namespace povwin
{

char                    PovLegacyRenderWinClass [] = CLASSNAMEPREFIX "LegacyRenderWinClass" ;

int                     renderwin_left = CW_USEDEFAULT ;
int                     renderwin_top = CW_USEDEFAULT ;
bool                    MakeRenderwinActive ;
unsigned                renderwin_flags = 0 ;

extern int              screen_origin_x ;
extern int              screen_origin_y ;
extern int              virtual_screen_width ;
extern int              virtual_screen_height ;
extern int              render_bitmap_depth ;
extern bool             rendering_animation ;
extern bool             preserve_bitmap ;
extern bool             first_frame ;
extern bool             RenderwinIsChild ;
extern bool             HideRenderWithMain ;
extern bool             main_window_hidden ;
extern bool             running_demo ;
extern bool             demo_mode ;
extern bool             benchmark_mode;
extern bool             temp_render_region ;
extern bool             UseAlpha ;
extern char             RegionStr [128] ;
extern char             TempRegionStr [128] ;
extern char             command_line [_MAX_PATH * 3] ;
extern HWND             main_window ;
extern HWND             toolbar_cmdline ;
extern unsigned         screen_width ;
extern unsigned         screen_height ;
extern HPALETTE         hPalApp ;
extern HPALETTE         hPalBitmap ;

int                     RenderwinPlacement = rpBesideAtFirstRender ;
int                     RenderwinSide = rsMostRoom ;
int                     RenderwinGap ;
int                     RenderwinShift ;
int                     RenderwinFollow = rfWhileMoving ;
bool                    RenderwinDragSelects ;
int                     RenderwinHdr = HdrAutomatic ;
int                     RenderwinHdrLimit ;

bool                    RenderwinPositionStored ;
bool                    RenderwinPlacementAdvice ;

static volatile LONG    PlacementPending ;          // a render has started and its window is not placed yet
static bool             PlacedThisSession ;

PictureWindow::PictureWindow (int& left, int& top) :
  Left (left), Top (top), Attached (false), AttachedRight (false), Zoom (1), XOffset (0), YOffset (0), Part (WholePart (0, 0)), Across (false), Down (false),
  Placing (false), SizeMove (false), Moved (false), Sized (false), DragPending (false), WheelTurns (0), WheelPixels (0), HdrInterval (0)
{
  SetRectEmpty (&ZoomedTo) ;
  Size.cx = Size.cy = 0 ;
  Dpi = DpiForSystem () ;
  Largest.x = Largest.y = DragFrom.x = DragFrom.y = 0 ;
}

// The render window's: a render that takes the window over goes on with it, and a new one goes where the last one was. (Not in
// the display, which a render's thread takes the place of while this thread may be using it.)
static PictureWindow    TheRenderWindow (renderwin_left, renderwin_top) ;

void RenderPlacementPending (void)
{
  InterlockedExchange (&PlacementPending, 1) ;
}

// whether the settings put the next render's window beside the main window
static bool PutsBeside (void)
{
  return (RenderwinPlacement == rpBesideAtEveryRender || (RenderwinPlacement == rpBesideAtFirstRender && !PlacedThisSession)) ;
}

// once per render, the first time its window is made or taken over: not between the frames of an animation
bool TakeRenderPlacement (void)
{
  return (InterlockedExchange (&PlacementPending, 0) != 0 && PutsBeside ()) ;
}

static BOOL CALLBACK AddMonitor (HMONITOR monitor, HDC, LPRECT, LPARAM data)
{
  std::vector<RenderMonitor> *list = reinterpret_cast<std::vector<RenderMonitor> *> (data) ;
  MONITORINFO mi ;
  mi.cbSize = sizeof (mi) ;
  if (GetMonitorInfo (monitor, &mi))
  {
    RenderMonitor m = { mi.rcMonitor, mi.rcWork } ;
    list->push_back (m) ;
  }
  return (TRUE) ;
}

static std::vector<RenderMonitor> AllMonitors (void)
{
  std::vector<RenderMonitor> list ;
  EnumDisplayMonitors (NULL, NULL, AddMonitor, reinterpret_cast<LPARAM> (&list)) ;
  return (list) ;
}

// The frame Windows draws (DWMWA_EXTENDED_FRAME_BOUNDS): since Windows 10 a window's rectangle includes a resize
// border that is not drawn, so frames that are to meet are measured by this. dwmapi is looked up, not linked.
static bool DrawnFrame (HWND hWnd, RECT *frame)
{
  typedef HRESULT (WINAPI *GetAttribute) (HWND, DWORD, PVOID, DWORD) ;
  static GetAttribute get = NULL ;
  static bool looked = false ;

  if (!looked)
  {
    looked = true ;
    HMODULE dwm = LoadLibraryA ("dwmapi.dll") ;
    if (dwm != NULL)
      get = (GetAttribute) GetProcAddress (dwm, "DwmGetWindowAttribute") ;
  }
  return (get != NULL && SUCCEEDED (get (hWnd, 9 /* DWMWA_EXTENDED_FRAME_BOUNDS */, frame, sizeof (RECT)))) ;
}

// how much of a window's frame is not drawn, on each side
static RECT HiddenFrame (HWND hWnd, const RECT &outer)
{
  RECT hidden = { 0, 0, 0, 0 } ;
  RECT drawn ;

  if (DrawnFrame (hWnd, &drawn))
    SetRect (&hidden, drawn.left - outer.left, drawn.top - outer.top, outer.right - drawn.right, outer.bottom - drawn.bottom) ;
  return (hidden) ;
}

// The main window's drawn frame where it is (maximised: its work area), or where it would be when restored if it is
// minimised or in the tray; Insets, the hidden border of an overlapped window here, gives the drawn frame of that
// restored place. False if it cannot be known.
static bool MainFrame (const RECT &insets, RECT *frame)
{
  if (main_window == NULL)
    return (false) ;
  if (!main_window_hidden && IsWindowVisible (main_window) && !IsIconic (main_window))
    return (DrawnFrame (main_window, frame)) ;
  WINDOWPLACEMENT wp ;
  wp.length = sizeof (wp) ;
  if (!GetWindowPlacement (main_window, &wp))
    return (false) ;
  // the restored place is in workspace coordinates: the work area's corner is its origin
  MONITORINFO mi ;
  mi.cbSize = sizeof (mi) ;
  if (!GetMonitorInfo (MonitorFromRect (&wp.rcNormalPosition, MONITOR_DEFAULTTONEAREST), &mi))
    return (false) ;
  if (wp.flags & WPF_RESTORETOMAXIMIZED)
  {
    *frame = mi.rcWork ;
    return (true) ;
  }
  OffsetRect (&wp.rcNormalPosition, mi.rcWork.left - mi.rcMonitor.left, mi.rcWork.top - mi.rcMonitor.top) ;
  frame->left = wp.rcNormalPosition.left + insets.left ;
  frame->top = wp.rcNormalPosition.top + insets.top ;
  frame->right = wp.rcNormalPosition.right - insets.right ;
  frame->bottom = wp.rcNormalPosition.bottom - insets.bottom ;
  return (true) ;
}

// What placing the render window beside the main window needs: its window rectangle and hidden border (measured on
// itself: DWM gives the drawn frame of a window that is not shown yet), the main window's drawn frame, the monitors
struct Beside
{
  RECT                        Outer ;
  RECT                        Insets ;
  RECT                        Main ;
  int                         Width ;               // of the drawn frame
  int                         Height ;
  std::vector<RenderMonitor>  Monitors ;
} ;

static bool MeasureBeside (HWND hWnd, Beside *b)
{
  if (hWnd == NULL || !GetWindowRect (hWnd, &b->Outer))
    return (false) ;
  b->Insets = HiddenFrame (hWnd, b->Outer) ;
  if (!MainFrame (b->Insets, &b->Main))
    return (false) ;
  b->Width = b->Outer.right - b->Outer.left - b->Insets.left - b->Insets.right ;
  b->Height = b->Outer.bottom - b->Outer.top - b->Insets.top - b->Insets.bottom ;
  b->Monitors = AllMonitors () ;
  return (!b->Monitors.empty ()) ;
}

static void MoveWindowTo (PictureWindow& w, HWND hWnd, const Beside &b, int x, int y) ;

static bool             MainMoves ;                 // the user is moving the main window (FollowMainWindow ())
static bool             SaidWithoutWindow ;         // the message pane has said why this render has no window

// The window beside the main window, its drawn frame touching the main window's (or as far from it as the gap
// says), and attached to it. When the place cannot be found, or the window is larger than the work area, it stays where
// it is.
static void PlaceWindowBeside (PictureWindow& w, HWND hWnd)
{
  Beside      b ;
  POINT       p ;
  bool        right ;

  if (!MeasureBeside (hWnd, &b) ||
      !PlaceBeside (b.Main, b.Width, b.Height, RenderwinSide, RenderwinGap, RenderwinShift, &b.Monitors [0], (int) b.Monitors.size (), &p, &right))
    return ;
  int x = p.x - b.Insets.left ;
  int y = p.y - b.Insets.top ;
  const bool moves = x != b.Outer.left || y != b.Outer.top ;
  w.Attached = true ;
  w.AttachedRight = right ;
  // (where a picture file's window is says nothing about the render window)
  if (&w == &TheRenderWindow)
  {
    PlacedThisSession = true ;
    if (moves && RenderwinPlacement == rpBesideAtFirstRender && RenderwinPositionStored)
      RenderwinPlacementAdvice = true ;
  }
  if (moves)
    MoveWindowTo (w, hWnd, b, x, y) ;
}

void PlaceRenderWindow (HWND hWnd)
{
  PlaceWindowBeside (TheRenderWindow, hWnd) ;
}

// whether the window goes where the main window is
static bool Follows (const PictureWindow& w)
{
  return (w.Attached && RenderwinPlacement != rpWhereLeft && RenderwinFollow != rfNever) ;
}

// An attached window back beside the main window, on its side. While the main window is being moved it stays on
// that side whatever the room (at the edge of the work area if need be); when the move has ended and it no longer fits
// wholly on that side, it is placed by the normal rule. It is not moved while the user moves or sizes it, when it is
// maximised, or while the main window is minimised or in the tray. A window that is hidden moves too, and one that is
// closed is put beside the main window when it is made again (CreateRenderWindow).
static void Follow (PictureWindow& w, HWND hWnd, bool final)
{
  Beside      b ;
  POINT       p ;
  bool        right ;

  if (!Follows (w) || (RenderwinFollow == rfAfterMoving && !final))
    return ;
  if (hWnd == NULL || w.SizeMove || IsZoomed (hWnd) || main_window_hidden || IsIconic (main_window))
    return ;
  if (!MeasureBeside (hWnd, &b))
    return ;
  int side = w.AttachedRight ? rsRight : rsLeft ;
  if (final && !FitsBeside (b.Main, b.Width, w.AttachedRight, RenderwinGap, &b.Monitors [0], (int) b.Monitors.size ()))
    side = RenderwinSide ;
  if (!PlaceBeside (b.Main, b.Width, b.Height, side, RenderwinGap, RenderwinShift, &b.Monitors [0], (int) b.Monitors.size (), &p, &right))
    return ;
  if (final)
    w.AttachedRight = right ;
  int x = p.x - b.Insets.left ;
  int y = p.y - b.Insets.top ;
  if (x != b.Outer.left || y != b.Outer.top)
    MoveWindowTo (w, hWnd, b, x, y) ;
}

static void MoveWindowTo (PictureWindow& w, HWND hWnd, const Beside &b, int x, int y)
{
  const RECT &main = b.Main ;
  WINDOWPLACEMENT wp ;
  wp.length = sizeof (wp) ;
  // (first: on a monitor of another scale the window gets another size during the move, and with that perhaps another place)
  w.Left = x ;
  w.Top = y ;
  if (IsIconic (hWnd) && GetWindowPlacement (hWnd, &wp))
  {
    // a minimised window keeps its state: its restored place moves (workspace coordinates)
    MONITORINFO mi ;
    mi.cbSize = sizeof (mi) ;
    if (GetMonitorInfo (MonitorFromRect (&main, MONITOR_DEFAULTTONEAREST), &mi))
    {
      OffsetRect (&wp.rcNormalPosition, x - (mi.rcWork.left - mi.rcMonitor.left) - wp.rcNormalPosition.left,
                  y - (mi.rcWork.top - mi.rcMonitor.top) - wp.rcNormalPosition.top) ;
      SetWindowPlacement (hWnd, &wp) ;
    }
  }
  else
    SetWindowPos (hWnd, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE) ;
}

// a WINDOWPLACEMENT has its places in workspace coordinates: how far those are from the screen's, for a window here
static POINT WorkspaceOrigin (const RECT& Window)
{
  MONITORINFO           info = { sizeof (info) } ;
  POINT                 origin = { 0, 0 } ;

  if (GetMonitorInfo (MonitorFromRect (&Window, MONITOR_DEFAULTTONEAREST), &info))
  {
    origin.x = info.rcWork.left - info.rcMonitor.left ;
    origin.y = info.rcWork.top - info.rcMonitor.top ;
  }
  return (origin) ;
}

// Where a window is when it is neither maximized nor minimized, as in a WINDOWPLACEMENT, changed so that all of it is seen: none of it
// behind the taskbar or where there is no monitor (any more), and no larger than there is room for. The window need not be shown
// yet, but it must be neither of the two now: that is when Windows says how much of its frame is drawn.
void SeenWhole (HWND hWnd, RECT *Place)
{
  std::vector<RenderMonitor> monitors = AllMonitors () ;
  RECT                  hidden = { 0, 0, 0, 0 } ;
  RECT                  outer ;

  if (monitors.empty ())
    return ;
  if (!IsZoomed (hWnd) && !IsIconic (hWnd) && GetWindowRect (hWnd, &outer))
    hidden = HiddenFrame (hWnd, outer) ;
  const POINT origin = WorkspaceOrigin (*Place) ;
  OffsetRect (Place, origin.x, origin.y) ;
  ShowEdges (Place, hidden, &monitors [0], (int) monitors.size ()) ;
  const POINT after = WorkspaceOrigin (*Place) ;
  OffsetRect (Place, -after.x, -after.y) ;
}

// how the window shows its picture, or will again when it is no longer maximized
static RenderPlace PlaceNow (const PictureWindow& w, HWND hWnd)
{
  RenderPlace           place = { w.Zoom, { 0, 0, 0, 0 }, w.XOffset, w.YOffset, w.Across, w.Down, w.Part } ;
  WINDOWPLACEMENT       wp = { sizeof (wp) } ;

  GetWindowRect (hWnd, &place.Window) ;
  if (IsZoomed (hWnd) && GetWindowPlacement (hWnd, &wp))
  {
    const POINT origin = WorkspaceOrigin (wp.rcNormalPosition) ;
    place.Window = wp.rcNormalPosition ;
    OffsetRect (&place.Window, origin.x, origin.y) ;
  }
  return (place) ;
}

// The room for a window at this scale, on the monitor where At is, or without it on the monitor that the window is on, or before it
// is made, the main window.
static RenderRoom RoomFor (HWND hWnd, int dpi, const POINT *At)
{
  MONITORINFO           info = { sizeof (info) } ;
  RenderRoom            room ;

  GetMonitorInfo (At != NULL ? MonitorFromPoint (*At, MONITOR_DEFAULTTONEAREST) :
                               MonitorFromWindow (hWnd != NULL ? hWnd : main_window, MONITOR_DEFAULTTONEAREST), &info) ;
  room.Work = info.rcWork ;
  WindowFrameForDpi (&room.Frame, WS_OVERLAPPEDWINDOW, dpi) ;
  room.BarWidth = SystemMetricForDpi (SM_CXVSCROLL, dpi) ;
  room.BarHeight = SystemMetricForDpi (SM_CYHSCROLL, dpi) ;
  room.MinWidth = SystemMetricForDpi (SM_CXMINTRACK, dpi) ;
  room.MinHeight = SystemMetricForDpi (SM_CYMINTRACK, dpi) ;
  return (room) ;
}

// whether the window has another size than when this was last asked
static bool SizeChanged (PictureWindow& w, HWND hWnd)
{
  const SIZE            before = w.Size ;
  RECT                  rect ;

  GetWindowRect (hWnd, &rect) ;
  w.Size.cx = rect.right - rect.left ;
  w.Size.cy = rect.bottom - rect.top ;
  return (w.Size.cx != before.cx || w.Size.cy != before.cy) ;
}

}

////////////////////////////////////////////////////////////////////////////////////////
//
// class WinLegacyDisplay
//
////////////////////////////////////////////////////////////////////////////////////////

namespace pov_frontend
{

using namespace povwin;

// The frames of a real-time render (+RTR) come through a mailbox (see AttachFrameMailbox() below). FrameLock is held
// by the UI thread while it takes a frame and puts it into the picture and the shared display buffer (+SM), while it
// ends the frames (FramesEnd()), adds to a status text (FrameStatus()) or clears the shared display buffer (Clear());
// and by the worker thread when a display gets its mailbox (AttachFrameMailbox()), when it hands the window to the
// next render's display (TakeOver()), when vfe is about to unmap the shared display buffer (SharedBufferUnmapping())
// and when a display goes (DetachFrameMailbox()). It is never held while a message is sent to another thread or while
// the program waits for one. (It is defined before
// gDisplay, so that it outlives a display that gDisplay still holds when the program ends.)
static std::mutex       FrameLock ;
static WinLegacyDisplay *MailboxDisplay ;           // the display taking a real-time render's frames (under FrameLock)
static UINT_PTR         FrameTimer ;                // the UI thread's one-shot timer for the next frame due, or 0
static LONGLONG         CounterFrequency ;          // of the performance counter

// A display's float picture for HDR (m_Floats) is set under PictureLock, by the worker thread (ClearFloats(),
// TakeOver(), Close()) or the UI thread while the worker thread waits for it, and copied under it by the UI thread,
// which shows it (WM_PAINT) and puts a real-time render's frames into it (TakeNewFrame(), under FrameLock: the frame
// lock is always taken first). The worker thread reads its own pointer without the lock.
static std::mutex       PictureLock ;
// Counts the changes to a display's picture, for the render shown under the text of a pane (CopyPicture() below).
// Whichever thread draws adds to it without a lock: two threads adding at once may lose one step, and the number
// still changes, which is all that is asked of it.
static volatile unsigned PictureChanges ;
// The picture's generation, for whose the picture is (pvunderlaygui.cpp): it moves when, and only when, the render
// window goes from holding the previous render's picture (or none) to holding pixels this render's display drew: when
// the display that is gDisplay draws its first pixels into a cleared bitmap, or when gDisplay becomes a display whose
// bitmap already holds drawn pixels (an animation's frame that keeps the previous frame's: no clear). It moves under
// the frame lock (DrawnLocked(), BecomeRenderWindow()), where CopyPicture() reads it with the pixels, so that a copy
// of the picture and its generation always go together.
static volatile LONG    PictureGeneration ;

// the render window has come to hold a render's own pixels: a new generation of the picture
static void TookPicture (void)
{
  InterlockedIncrement (&PictureGeneration) ;
  PictureChanges++ ;
}
// the render window's timer for looking at the monitors again (HDR switched on or off, a new white level or peak):
// twice a second while its monitor is in HDR mode, every five seconds otherwise (HdrWatchInterval())
static const UINT_PTR   HdrTimer = 0x4844 ;

// the window's timer follows the interval the monitors were last found to ask for
static void FollowWatchInterval (PictureWindow& w, HWND hwnd)
{
  if (HdrWatchInterval () != w.HdrInterval)
  {
    w.HdrInterval = HdrWatchInterval () ;
    SetTimer (hwnd, HdrTimer, w.HdrInterval, NULL) ;
  }
}

// the monitors looked at again for the render window: true when its picture should be painted again
static bool WatchMonitors (PictureWindow& w, HWND hwnd)
{
  bool changed = HdrWatch (hwnd) ;
  FollowWatchInterval (w, hwnd) ;
  return (changed) ;
}

shared_ptr<Display> gDisplay;
// The displays that another one has taken the place of as gDisplay. The render's thread makes that change, in an animation for every
// frame, while the UI thread may be at work with the old one: in its window procedure (all frames have the same window), or with the
// pointer that GetLastRender () gave. So it is the UI thread that lets them go (LetDisplaysGo ()).
static std::vector<shared_ptr<Display>> DisplaysBefore ;    // under FrameLock
RenderWindows<Display> gWindows;

// what belongs to a window that shows a picture (the UI thread)
static PictureWindow& StateOf (HWND hWnd)
{
  WinLegacyDisplay *p = dynamic_cast<WinLegacyDisplay *> (gWindows.Picture ()) ;
  return (p != NULL && p->GetHandle () == hWnd ? p->GetWindow () : TheRenderWindow) ;
}

BitmapInfo WinLegacyDisplay::m_BitmapTemplate;

WinLegacyDisplay::WinLegacyDisplay(unsigned int w, unsigned int h, vfeSession *session, bool visible, PictureWindow *Own) :
  WinDisplay(w, h, session, visible), m_Window (Own != NULL ? *Own : TheRenderWindow)
{
  m_BitmapSurface = NULL;
  m_LastY = 0;
  m_BytesPerLine = 0;
  m_ErrorBitmap = NULL;
  m_RBand = 0;
  m_LastMouseX = -1;
  m_LastMouseY = -1;
  m_Depth8Bit = render_bitmap_depth <= 8 ;
  m_RealTime = session != NULL && session->GetRealTimeRaytracing() ;
  m_Rendering = true;
  m_Initialised = false;
  m_GivenUp = false;
  m_FrameSignalled = 0;
  m_FramesEnded = false;
  m_SharedBufferGoing = false;
  m_LastSerial = 0;
  m_FramesShown = 0;
  m_FramesDropped = 0;
  m_FramesDisorder = 0;
  m_ConvertMicroseconds = 0;
  m_EncodeMicroseconds = 0;
  m_NextFrameDue = 0;
  m_FrameInterval = 0;
  m_FrameMonitor = NULL;
  m_BandShown = false;
  m_SelectArea = false;
  m_Drawn = false;
  m_Counted = false;
}

void WinLegacyDisplay::DrawnLocked(void)
{
  if (m_Drawn)
    return;
  m_Drawn = true;
  if (gDisplay.get() == this && !m_Counted)
  {
    m_Counted = true;
    TookPicture ();
  }
}

void WinLegacyDisplay::Drawn(void)
{
  // (only this display's drawing thread sets it; once true, nothing here needs the lock again)
  if (m_Drawn)
    return;
  std::lock_guard<std::mutex> lock (FrameLock);
  DrawnLocked ();
}

void WinLegacyDisplay::BecomeRenderWindow(void)
{
  const shared_ptr<Display> mine = m_Session->GetDisplay ();
  std::lock_guard<std::mutex> lock (FrameLock);

  if (gDisplay != nullptr)
    DisplaysBefore.push_back (gDisplay);
  gDisplay = mine;
  if (gDisplay.get() == this && m_Drawn && !m_Counted)
  {
    m_Counted = true;
    TookPicture ();
  }
}

// The UI thread, between two messages. (A window procedure may be waiting under this one, for the answer to a question or while the
// window is moved: those places use nothing of their display afterwards.)
void WinLegacyDisplay::LetDisplaysGo (void)
{
  std::vector<shared_ptr<Display>> gone ;

  {
    std::lock_guard<std::mutex> lock (FrameLock) ;
    gone.swap (DisplaysBefore) ;
  }
  // (they go here, after the lock: Close () may take it)
}

WinLegacyDisplay::~WinLegacyDisplay()
{
  DetachFrameMailbox();
  Close();
}

bool WinLegacyDisplay::TakeOver(WinDisplay *display)
{
  WinLegacyDisplay *p = dynamic_cast<WinLegacyDisplay *>(display);
  if (p == NULL)
    return (false);
  if (m_Initialised == true)
    return (false);
  if (m_Depth8Bit != p->m_Depth8Bit)
    return (false);
  // the window of a real-time render can have opened at another zoom than that of any other render (OpeningPlace ())
  if (m_RealTime != p->m_RealTime)
    return (false);
  if ((GetWidth() != p->GetWidth()) || (GetHeight() != p->GetHeight()))
    return (false);
  // one whose window could not be made has nothing to give: this one makes its own
  if (p->m_GivenUp || (p->m_Handle == NULL) || (p->m_BitmapSurface == NULL))
    return (false);

  // the UI thread may be putting a real-time render's frame into the picture: that is finished first, and the display
  // given up takes no frame into it afterwards (its bitmap is gone)
  std::lock_guard<std::mutex> lock (FrameLock);

  // (The window procedure of the other display may be at work just now. The picture that it reads lives on with this display, and
  // the display itself until the UI thread lets it go: LetDisplaysGo (). It keeps the window's handle too: what has been begun for
  // the window, such as painting it, must be ended for the same one.)
  m_Bitmap = p->m_Bitmap;
  m_BitmapSurface = p->m_BitmapSurface;
  m_Handle = p->m_Handle;
  m_RBand = p->m_RBand;
  m_BandShown = p->m_BandShown;
  m_RB1 = p->m_RB1;
  m_RB2 = p->m_RB2;
  m_LastMouseX = p->m_LastMouseX;
  m_LastMouseY = p->m_LastMouseY;
  m_BytesPerLine = p->m_BytesPerLine;
  m_Depth8Bit = p->m_Depth8Bit;
  m_Initialised = true;
  // the pixels drawn come with the bitmap (the creator clears them, unless an animation keeps the frame before)
  m_Drawn = p->m_Drawn;
  m_Counted = false;
  p->m_Drawn = false;
  {
    std::lock_guard<std::mutex> picture (PictureLock);
    m_Floats = p->m_Floats;
    p->m_Floats.reset ();
  }

  SetWindowLongPtr (m_Handle, 0, LONG_PTR (this));
  p->m_GivenUp = true;
  p->m_BitmapSurface = NULL;
  PictureChanges++ ;

  return (true) ;
}

// Whether the window that is being made goes beside the main window. For that of a picture file also where it goes otherwise:
// where the window in front is, or with none there where the next render's would be. What is remembered for the render window
// stays as it is.
bool WinLegacyDisplay::OpensBeside (void)
{
  if (IsRender ())
    return (TakeRenderPlacement ()) ;
  const PictureWindow&  at = StateOf (GetRenderwinHandle ()) ;
  m_Window.Left = at.Left ;
  m_Window.Top = at.Top ;
  m_Window.Attached = at.Attached ;
  m_Window.AttachedRight = at.AttachedRight ;
  return (gWindows.Picture () == NULL && PutsBeside ()) ;
}

// How large a new window is with the frame of this scale: for all of the picture, but not larger than its monitor has room for. That
// is the main window's if it goes beside that. And its place (m_Window.Left, m_Window.Top) moved to where all of it can be seen.
// How much of the frame is drawn, Windows only says once there is the window: until then it is not taken from behind the taskbar.
void WinLegacyDisplay::OpeningPlace (int Dpi, bool Beside, int *Width, int *Height)
{
  const RenderRoom      room = RoomFor (m_Handle, Dpi, NULL) ;
  std::vector<RenderMonitor> monitors = AllMonitors () ;
  SIZE                  largest = { (int) screen_width - 64, (int) screen_height - 48 } ;
  RECT                  hidden = { 0, 0, 0, 0 } ;
  RECT                  outer ;

  if (m_Handle != NULL && GetWindowRect (m_Handle, &outer))
    hidden = HiddenFrame (m_Handle, outer) ;
  if (!monitors.empty ())
  {
    // (the corner of the picture: that of the frame, which is not drawn, can be on the monitor before)
    RECT at = { m_Window.Left + room.Frame.left, m_Window.Top + room.Frame.top, m_Window.Left + room.Frame.left + 1, m_Window.Top + room.Frame.top + 1 } ;
    if (Beside)
      MainFrame (hidden, &at) ;
    largest = LargestNewWindow (monitors [MonitorOf (at, &monitors [0], (int) monitors.size ())], hidden) ;
  }
  if (m_RealTime)
    m_Window.Zoom = RealTimeZoom (GetWidth (), GetHeight (), room.Frame, largest, (int) GetHKCU ("RTR", "Zoom", 0U)) ;
  const SIZE size = OpeningSize (ShownWidth (), ShownHeight (), room, largest) ;
  const int width = *Width = size.cx ;
  const int height = *Height = size.cy ;
  if (m_Window.Left < screen_origin_x)
    m_Window.Left = screen_origin_x ;
  if (m_Window.Top < screen_origin_y)
    m_Window.Top = screen_origin_y ;
  if (m_Window.Left + width > virtual_screen_width + screen_origin_x)
    m_Window.Left = virtual_screen_width - width + screen_origin_x ;
  if (m_Window.Top + height > virtual_screen_height + screen_origin_y)
    m_Window.Top = virtual_screen_height - height + screen_origin_y ;
  // the rectangle of all monitors can hold space that no monitor shows: a window there goes onto the nearest monitor
  RECT where = { m_Window.Left, m_Window.Top, m_Window.Left + width, m_Window.Top + height } ;
  if (!monitors.empty ())
  {
    OntoAMonitor (&where, &monitors [0], (int) monitors.size ()) ;
    if (m_Handle != NULL)
      ShowEdges (&where, hidden, &monitors [0], (int) monitors.size ()) ;
    m_Window.Left = where.left ;
    m_Window.Top = where.top ;
    *Width = where.right - where.left ;
    *Height = where.bottom - where.top ;
  }
}

// A render whose picture cannot be shown goes on without a window, as with -D. The message pane says why, for an animation only once. (Why no
// window comes for a picture file, a message box says.)
void WinLegacyDisplay::RendersWithoutWindow (const char *Why)
{
  char                  str [200] ;

  if (!IsRender () || SaidWithoutWindow)
    return ;
  SaidWithoutWindow = true ;
  sprintf_s (str, "The render goes on without a window, because %s a picture of %u x %u pixels.", Why, GetWidth (), GetHeight ()) ;
  buffer_message (mIDE, str, true) ;
}

bool WinLegacyDisplay::CreateRenderWindow (void)
{
  int                   width ;
  int                   height ;
  const bool            beside = OpensBeside () ;

  if (m_Handle != NULL)
    DestroyWindow (m_Handle) ;
  m_Handle = NULL ;

  // whether a monitor is in HDR mode now: Clear() below keeps a float picture if one is
  HdrWatch (NULL) ;

  if (IsRender ())
    renderwin_flags = 0 ;
  m_Window.XOffset = m_Window.YOffset = 0 ;
  m_Window.Zoom = OpeningZoom() ;
  m_Window.Part = WholePart (GetWidth(), GetHeight()) ;
  m_Window.Across = m_Window.Down = false ;
  SetRectEmpty (&m_Window.ZoomedTo) ;
  m_Window.Zooms.Forget () ;
  // what the user was doing with the window before this one has ended with it: no message says so
  m_Window.SizeMove = m_Window.DragPending = false ;
  m_Window.WheelTurns = m_Window.WheelPixels = 0 ;
  m_Window.Caption = "POV-Ray" ;
  // (most windows are on the main window's monitor: if this one is not, its scale is known when it is there)
  m_Window.Dpi = DpiForWindowOrSystem (main_window) ;
  const bool byMain = beside || Follows (m_Window) ;
  OpeningPlace (m_Window.Dpi, byMain, &width, &height) ;

  delete[] m_BitmapSurface ;
  m_BitmapSurface = NULL ;
  if (!BitmapCanBeDrawn (GetWidth (), GetHeight (), m_Depth8Bit ? 8 : 24))
  {
    RendersWithoutWindow ("Windows cannot draw") ;
    return (false) ;
  }
  m_Bitmap = m_BitmapTemplate ;
  m_Bitmap.header.biSize = sizeof (BITMAPINFOHEADER) ;
  m_Bitmap.header.biWidth = GetWidth() ;
  m_Bitmap.header.biHeight = GetHeight() ;
  m_Bitmap.header.biPlanes = 1 ;
  m_Bitmap.header.biBitCount = m_Depth8Bit ? 8 : 24 ;
  m_Bitmap.header.biCompression = BI_RGB ;
  m_Bitmap.header.biClrUsed = m_Depth8Bit ? 256 : 0 ;
  m_BytesPerLine = (int) BitmapRowBytes (GetWidth (), m_Bitmap.header.biBitCount) ;
  m_Bitmap.header.biSizeImage = m_BytesPerLine * GetHeight() ;
  m_Bitmap.header.biClrImportant = 0 ;
  // (for test tools: with this property on the main window there is no memory for it)
  if (GetPropA (main_window, "PovPicture.NoWindow") == NULL)
    m_BitmapSurface = new (std::nothrow) unsigned char [m_Bitmap.header.biSizeImage] ;
  if (m_BitmapSurface == NULL)
  {
    RendersWithoutWindow ("there is not enough free memory to show") ;
    return (false);
  }

  Clear () ;

  // (WS_CLIPCHILDREN: the HDR presenter's window, when there is one, covers the client area)
  if ((m_Handle = CreateWindowEx (0,
                                  PovLegacyRenderWinClass,
                                  m_Window.Caption.c_str (),
                                  WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                  m_Window.Left,
                                  m_Window.Top,
                                  width,
                                  height,
                                  RenderwinIsChild ? main_window : NULL,
                                  NULL,
                                  hInstance,
                                  NULL)) == NULL)
  {
    return (false) ;
  }

  // store a pointer to this instance for the window procedure
  SetWindowLongPtr (m_Handle, 0, LONG_PTR (this));

  // its scale, and how much of its frame is drawn, are known now
  m_Window.Dpi = DpiForWindowOrSystem (m_Handle) ;
  OpeningPlace (m_Window.Dpi, byMain, &width, &height) ;
  m_Window.Placing = true ;
  SetWindowPos (m_Handle, NULL, m_Window.Left, m_Window.Top, width, height, SWP_NOZORDER | SWP_NOACTIVATE) ;
  m_Window.Placing = false ;
  SizeChanged (m_Window, m_Handle) ;
  // (a real-time render has no progress that the title would tell: what this says now, it says until the render is stopped)
  if (m_RealTime)
    Title () ;

  // a file dropped here is taken as one dropped on the main window
  DragAcceptFiles (m_Handle, TRUE) ;

  // HDR follows the window's monitor: looked at now, and again from time to time (WatchMonitors ())
  m_Window.HdrInterval = 0 ;
  WatchMonitors (m_Window, m_Handle) ;

  // beside the main window, before it is shown, if this render is one that puts it there; else, if it is attached,
  // beside the main window where that is now
  if (beside)
    PlaceWindowBeside (m_Window, m_Handle) ;
  else
    Follow (m_Window, m_Handle, true) ;

  SetBars (m_Handle) ;

  SetClassLongPtr (m_Handle, GCLP_HCURSOR, (LONG_PTR) LoadCursor (NULL, m_Rendering ? IDC_ARROW : IDC_CROSS)) ;

  InvalidateRect (m_Handle, NULL, false) ;
  return (true) ;
}

void WinLegacyDisplay::Initialise()
{
  // map the shared display buffer (+SM) first: if that fails, the render fails without a window.
  // this must happen before the test below, since a display that took over the window of the
  // previous render (see TakeOver()) is already marked as initialised.
  InitialiseSharedBuffer();
  if (m_Initialised)
  {
    // the window of the previous render, taken over: back beside the main window if this render puts it there
    if (m_Handle != NULL && TakeRenderPlacement ())
      SendMessage (main_window, CREATE_RENDERWIN_MESSAGE, 1, LPARAM (m_Handle)) ;
    return;
  }
  m_Initialised = true;
  // we do this so that the window is created in the context of the main UI thread
  if (SendMessage (main_window, CREATE_RENDERWIN_MESSAGE, 0, LPARAM (this)) == false)
    return ;
  if (m_VisibleOnCreation)
    Show();
  ExternalEvent (EventDisplayInit, MAKELONG (GetWidth(), GetHeight())) ;
}

void WinLegacyDisplay::Close()
{
  if (m_Handle != NULL && !m_GivenUp)
  {
    // we can't destroy the window ourselves as we most likely aren't the owning thread
    SendMessage (main_window, WM_COMMAND, CM_RENDERDESTROY, (LPARAM) m_Handle);
    m_Handle = NULL ;
  }
  if (m_BitmapSurface != NULL)
  {
    // the UI thread may be copying the picture (CopyPicture())
    std::lock_guard<std::mutex> lock (FrameLock) ;
    delete[] m_BitmapSurface ;
    m_BitmapSurface = NULL ;
    PictureChanged () ;
  }
  if (m_ErrorBitmap != NULL)
  {
    DeleteObject (m_ErrorBitmap) ;
    m_ErrorBitmap = NULL ;
  }
  std::lock_guard<std::mutex> lock (PictureLock) ;
  m_Floats.reset () ;
}

// The render asks for its window: once the scene has been parsed, in an animation for every frame. That is on a thread of its
// own: whether the window comes, and how, is the UI thread's to say (RenderWindowAsked()).
void WinLegacyDisplay::Show()
{
  if (gDisplay.get() != this)
    BecomeRenderWindow () ;
  PostMessage (main_window, RENDER_SHOW_MESSAGE, 0, 0) ;
}

inline void WinLegacyDisplay::SetPixel (unsigned int x, unsigned int y, const pov_frontend::Display::RGBA8 *colour)
{
  if (m_Depth8Bit)
  {
    unsigned char *p = BitmapRow (y) + x ;
    unsigned char dither = dither8x8 [((x & 7) << 3) | (y & 7)] ;
    *p = 20 + div51 [colour->red] + (mod51 [colour->red] > dither) +
              mul6 [div51 [colour->green] + (mod51 [colour->green] > dither)] +
              mul36 [div51 [colour->blue] + (mod51 [colour->blue] > dither)] ;
  }
  else
  {
    unsigned char *p = BitmapRow (y) + x * 3 ;
    if (pov_frontend::UseAlpha && colour->alpha < 255)
    {
      uint backColor = (x & 8) == (y & 8) ? (uint) (255 - colour->alpha) * 0xff : (uint) (255 - colour->alpha) * 0xc0 ;
      *p++ = (unsigned char) (((uint) colour->blue * colour->alpha + backColor) / 255) ;
      *p++ = (unsigned char) (((uint) colour->green * colour->alpha + backColor) / 255) ;
      *p++ = (unsigned char) (((uint) colour->red * colour->alpha + backColor) / 255) ;
    }
    else
    {
      *p++ = colour->blue ;
      *p++ = colour->green ;
      *p++ = colour->red ;
    }
  }
}

inline void WinLegacyDisplay::SetPixel (unsigned int x, unsigned int y, unsigned char colour)
{
  if (m_Depth8Bit)
  {
    unsigned char *p = BitmapRow (y) + x ;
    unsigned char dither = dither8x8 [((x & 7) << 3) | (y & 7)] ;
    *p = 20 + div51 [colour] + (mod51 [colour] > dither) +
              mul6 [div51 [colour] + (mod51 [colour] > dither)] +
              mul36 [div51 [colour] + (mod51 [colour] > dither)] ;
  }
  else
  {
    unsigned char *p = BitmapRow (y) + x * 3 ;
    *p++ = colour ;
    *p++ = colour ;
    *p++ = colour ;
  }
}

void WinLegacyDisplay::PutRow (unsigned y, const unsigned char *bgr)
{
  if (m_BitmapSurface == NULL || y >= GetHeight ())
    return ;
  if (!m_Depth8Bit)
  {
    memcpy (BitmapRow (y), bgr, (size_t) GetWidth () * 3) ;
    return ;
  }
  for (unsigned x = 0 ; x < GetWidth () ; x++, bgr += 3)
  {
    RGBA8 colour ;
    colour.red = bgr [2] ;
    colour.green = bgr [1] ;
    colour.blue = bgr [0] ;
    colour.alpha = 255 ;
    SetPixel (x, y, &colour) ;
  }
}

void WinLegacyDisplay::DrawPixel(unsigned int x, unsigned int y, const RGBA8& colour)
{
  SharedBufferDrawPixel(x, y, colour);
  unsigned char         Red = colour.red ;
  unsigned char         Green = colour.green ;
  unsigned char         Blue = colour.blue ;
  unsigned char         Alpha = colour.alpha ;

  ExternalDisplayPlot (x, y, Red, Green, Blue, Alpha) ;
  if ((int) x == -1 || (int) y == -1)
  {
    m_LastY = 0 ;
    return ;
  }
  if (x >= GetWidth() || y >= GetHeight())
    return ;
  if (m_BitmapSurface == NULL)
    return ;
  InvalidatePixelBlock (0, m_LastY, GetWidth(), m_LastY) ;
  m_LastY = y ;
  SetPixel (x, y, &colour) ;
  Drawn () ;
}

void WinLegacyDisplay::DrawRectangleFrame(unsigned int x1, unsigned int y1, unsigned int x2, unsigned int y2, const RGBA8& colour)
{
  if (m_BitmapSurface == NULL)
    return ;

  // try to keep the lines coherent to avoid unnecessary calls to InvalidatePixelBlock()
  for (unsigned int x = x1; x <= x2; x++)
    SetPixel(x, y1, &colour);
  for (unsigned int x = x1; x <= x2; x++)
    SetPixel(x, y2, &colour);
  for (unsigned int y = y1; y <= y2; y++)
  {
    SetPixel(x1, y, &colour);
    SetPixel(x2, y, &colour);
  }
  Drawn () ;
  InvalidatePixelBlock (x1, y1, x2, y1) ;
  InvalidatePixelBlock (x1, y1, x1, y2) ;
  InvalidatePixelBlock (x1, y2, x2, y2) ;
  InvalidatePixelBlock (x2, y1, x2, y2) ;
}

void WinLegacyDisplay::DrawFilledRectangle(unsigned int x1, unsigned int y1, unsigned int x2, unsigned int y2, const RGBA8& colour)
{
  SharedBufferDrawFilledRectangle(x1, y1, x2, y2, colour);
  if (GetWidth() == 0 || GetHeight() == 0)
    return;

  if (x2 >= GetWidth())
    x2 = GetWidth() - 1 ;

  if (y2 >= GetHeight())
    y2 = GetHeight() - 1 ;

  if (x1 > x2 || y1 > y2)
    return ;

  unsigned char         Red = colour.red ;
  unsigned char         Green = colour.green ;
  unsigned char         Blue = colour.blue ;
  unsigned char         Alpha = colour.alpha ;

  ExternalDisplayPlotRect (x1, y1, x2, y2, Red, Green, Blue, Alpha) ;

  if (m_BitmapSurface == NULL)
    return ;

  for (unsigned int y = y1 ; y <= y2; y++)
    for (unsigned int x = x1; x <= x2; x++)
      SetPixel (x, y, &colour) ;
  Drawn () ;
  InvalidatePixelBlock (x1, y1, x2, y2) ;
}

void WinLegacyDisplay::DrawPixelBlock(unsigned int x1, unsigned int y1, unsigned int x2, unsigned int y2, const RGBA8 *colour)
{
  SharedBufferDrawPixelBlock(x1, y1, x2, y2, colour);
#ifdef RTR_SUPPORT
  if (m_Session->GetRealTimeRaytracing() == true)
    NextFrame();
#endif
  if (m_BitmapSurface == NULL)
    return ;
  if (x1 >= GetWidth() || x2 >= GetWidth())
    return ;
  if (y1 >= GetHeight() || y2 >= GetHeight())
    return ;
  ExternalDisplayPlotBlock (x1, y1, x2, y2, colour) ;
  if (gDisplay.get() != this)
    BecomeRenderWindow () ;
  for (unsigned int y = y1 ; y <= y2; y++)
    for (unsigned int x = x1; x <= x2; x++)
      SetPixel (x, y, colour++) ;
  Drawn () ;
  PictureChanges++ ;
  if (m_Session->GetRealTimeRaytracing() == true)
  {
    const HWND hWnd = m_Handle ;                    // (NULL once the window has gone: that would be the whole screen)
    HDC hdc = hWnd != NULL ? GetDC (hWnd) : NULL ;
    if (hdc == NULL)
      return ;
    PaintPicture (hdc) ;
    ReleaseDC (hWnd, hdc);
    // the HDR presenter's window, when there is one, covers what was drawn here: it shows the frame when painted
    if (m_Floats != nullptr)
      InvalidatePixelBlock (x1, y1, x2, y2) ;
  }
  else
    InvalidatePixelBlock (x1, y1, x2, y2) ;
}

RenderView WinLegacyDisplay::View (void)
{
  RECT                  rect ;

  if (IsZoomed (m_Handle) && GetClientRect (m_Handle, &rect))
    return (MaximizedView (GetWidth(), GetHeight(), rect.right, rect.bottom)) ;
  return (ScrolledView (ShownWidth(), ShownHeight(), m_Window.XOffset, m_Window.YOffset)) ;
}

// the picture where it is in the window, and black where the window has room beside it
void WinLegacyDisplay::PaintPicture (HDC hdc)
{
  const RenderView      view = View () ;
  const unsigned char   *surface = m_BitmapSurface ;            // (it can go to the next frame's display while this is painted)
  RECT                  rect ;

  if (surface == NULL)
  {
    // it has gone there already, and the window with it: that display paints
    if (m_GivenUp)
      InvalidateRect (m_Handle, NULL, false) ;
    return ;
  }
  GetClientRect (m_Handle, &rect) ;
  int oldMode = SetStretchBltMode (hdc, STRETCH_DELETESCANS) ;
  if (hPalApp)
  {
    SelectPalette (hdc, hPalApp, false) ;
    RealizePalette (hdc) ;
  }
  if (view.Left > 0)
    BitBlt (hdc, 0, 0, view.Left, rect.bottom, NULL, 0, 0, BLACKNESS) ;
  if (view.Left + view.Width < rect.right)
    BitBlt (hdc, view.Left + view.Width, 0, rect.right - view.Left - view.Width, rect.bottom, NULL, 0, 0, BLACKNESS) ;
  if (view.Top > 0)
    BitBlt (hdc, 0, 0, rect.right, view.Top, NULL, 0, 0, BLACKNESS) ;
  if (view.Top + view.Height < rect.bottom)
    BitBlt (hdc, 0, view.Top + view.Height, rect.right, rect.bottom - view.Top - view.Height, NULL, 0, 0, BLACKNESS) ;
  if (StretchDIBits (hdc,
                     view.Left,
                     view.Top,
                     view.Width,
                     view.Height,
                     0,
                     0,
                     m_Bitmap.header.biWidth,
                     m_Bitmap.header.biHeight,
                     surface,
                     (LPBITMAPINFO) &m_Bitmap,
                     DIB_RGB_COLORS,
                     SRCCOPY) <= 0)
  {
    // hmmmm ... it seems we've run into a Windows bug of some form. When rendering a
    // large scene file (it used some 200mb of swap plus 80+mb of real memory on a 128mb
    // box) at a resolution of 1280x1024 (same as screen resolution) on Windows NT 4.0,
    // StretchDIBits () was observed to return zero (which is not failure, but not success
    // either :).

    BitBlt (hdc, 0, 0, view.Width, view.Height, NULL, 0, 0, WHITENESS) ;
    if (m_ErrorBitmap == NULL)
      m_ErrorBitmap = LoadBitmap (hInstance, MAKEINTRESOURCE (BMP_STRETCHDIBITS)) ;
    HDC hdcMemory = CreateCompatibleDC (hdc) ;
    HBITMAP oldBmp = (HBITMAP) SelectObject (hdcMemory, m_ErrorBitmap) ;
    BitBlt (hdc, rect.right / 2 - 157, rect.bottom / 2 - 10, 315, 21, hdcMemory, 0, 0, SRCCOPY) ;
    SelectObject (hdcMemory, oldBmp) ;
    DeleteDC (hdcMemory) ;
  }
  SetStretchBltMode (hdc, oldMode) ;
}

////////////////////////////////////////////////////////////////////////////////////////
//
// HDR: the pixels as floats (see pvhdr.cpp)
//
// While HDR is Automatic and a monitor is in HDR mode, every pixel given to the display is also kept as 16-bit floats,
// so that the picture can be shown in HDR on that monitor, also when the window moves there after the render. The
// 8-bit calls that follow the float calls fill the bitmap as before: saving, copying, the 8-bit palette display and
// the GDI path all use it. A picture rendered while no monitor was in HDR mode, or with a gap (HDR switched off
// during the render), is shown with GDI until the next render.
//
////////////////////////////////////////////////////////////////////////////////////////

// The main window: WM_DISPLAYCHANGE or WM_SETTINGCHANGE. Windows documents no message for HDR switched on or off
// (it may come with WM_DISPLAYCHANGE); a monitor plugged in or out, or a new mode, does send one. The monitors are
// looked at again at once, besides the render window's timer.
void WinLegacyDisplay::DisplayChanged(void)
{
  HWND hwnd = GetRenderwinHandle () ;

  if (hwnd == NULL)
  {
    HdrWatch (NULL) ;
    return ;
  }
  if (WatchMonitors (StateOf (hwnd), hwnd))
    PovInvalidateRect (hwnd, NULL, false) ;
}

// the worker thread, before each set of pixels
bool WinLegacyDisplay::WantsFloatPixels()
{
  if (m_Floats == nullptr || !m_Floats->Complete ())
    return (false) ;
  if (!HdrKeepFloats ())
  {
    m_Floats->SetIncomplete () ;
    return (false) ;
  }
  return (true) ;
}

void WinLegacyDisplay::DrawPixelFloat(unsigned int x, unsigned int y, const RGBAFloat& colour)
{
  if (m_Floats != nullptr)
    m_Floats->Put (x, y, &colour.red, UseAlpha) ;
}

void WinLegacyDisplay::DrawFilledRectangleFloat(unsigned int x1, unsigned int y1, unsigned int x2, unsigned int y2, const RGBAFloat& colour)
{
  if (m_Floats != nullptr)
    m_Floats->PutRectangle (x1, y1, x2, y2, &colour.red, UseAlpha) ;
}

void WinLegacyDisplay::DrawPixelBlockFloat(unsigned int x1, unsigned int y1, unsigned int x2, unsigned int y2, const RGBAFloat *colour)
{
  if (m_Floats != nullptr)
    m_Floats->PutBlock (x1, y1, x2, y2, reinterpret_cast<const float *> (colour), UseAlpha) ;
}

// Clear(): a float picture, cleared, while a monitor is in HDR mode (never with the 8-bit palette display, nor for a
// picture larger than the presenter can show, or in the 32-bit build than is safe to keep: HdrPicture::Fits()); none
// otherwise. Without memory for it the picture is shown with GDI. Nothing may be thrown from here: this runs in the
// window procedure that makes the render window (CreateRenderWindow()) and in the worker thread's display creator.
void WinLegacyDisplay::ClearFloats(void)
{
  std::shared_ptr<HdrPicture> floats = m_Floats ;

  if (HdrKeepFloats () && !m_Depth8Bit && HdrPicture::Fits (GetWidth (), GetHeight ()))
  {
    if (floats != nullptr && floats->Width == GetWidth () && floats->Height == GetHeight ())
      floats->Clear () ;
    else
    {
      try
      {
        floats = std::make_shared<HdrPicture> (GetWidth (), GetHeight ()) ;
      }
      catch (...)
      {
        floats.reset () ;
      }
    }
  }
  else
    floats.reset () ;
  std::lock_guard<std::mutex> lock (PictureLock) ;
  m_Floats = floats ;
}

// WM_PAINT: the HDR presenter shows the float picture where the GDI path puts the bitmap, with the selection being
// dragged. False when GDI is to paint: no float picture, HDR off or not available on the window's monitor, or presenting
// failed.
bool WinLegacyDisplay::PaintHdr(void)
{
  std::shared_ptr<HdrPicture> floats ;
  const RenderView      where = View () ;
  HdrView               view ;

  {
    std::lock_guard<std::mutex> lock (PictureLock) ;
    floats = m_Floats ;
  }
  view.Left = where.Left ;
  view.Top = where.Top ;
  view.Width = where.Width ;
  view.Height = where.Height ;
  view.Band = m_RBand != 0 && m_BandShown ;
  SetRect (&view.BandRect, m_RB1.x, m_RB1.y, m_RB2.x, m_RB2.y) ;
  bool painted = HdrPaint (m_Handle, floats, view) ;
  // painting looks at the monitors itself when the window turns out to be on another one
  FollowWatchInterval (m_Window, m_Handle) ;
  return (painted) ;
}

////////////////////////////////////////////////////////////////////////////////////////
//
// The zoom: the window grows and shrinks with its picture (the rules for where it goes are in pvrenderview.h)
//
////////////////////////////////////////////////////////////////////////////////////////

int WinLegacyDisplay::ShownWidth (void)
{
  return (ZoomedSize (GetWidth (), m_Window.Zoom)) ;
}

int WinLegacyDisplay::ShownHeight (void)
{
  return (ZoomedSize (GetHeight (), m_Window.Zoom)) ;
}

// the zoom that shows the whole picture, with the room at the edges of the screen that CreateRenderWindow () leaves
double WinLegacyDisplay::ScreenZoom (void)
{
  const RenderRoom      room = RoomFor (m_Handle, DpiForWindowOrSystem (m_Handle), NULL) ;

  return (FitZoom (GetWidth (), GetHeight (),
                   MIN ((int) (room.Work.right - room.Work.left), (int) screen_width) - 64 - (room.Frame.left + room.Frame.right),
                   MIN ((int) (room.Work.bottom - room.Work.top), (int) screen_height) - 48 - (room.Frame.top + room.Frame.bottom))) ;
}

double WinLegacyDisplay::ZoomNow (void)
{
  RECT                  rect ;

  if (m_Handle == NULL || !IsZoomed (m_Handle) || !GetClientRect (m_Handle, &rect) || rect.right <= 0 || rect.bottom <= 0)
    return (m_Window.Zoom) ;
  return (MIN ((double) rect.right / GetWidth (), (double) rect.bottom / GetHeight ())) ;
}

bool WinLegacyDisplay::Dragging (void)
{
  return (m_Window.SizeMove || GetCapture () == m_Handle) ;
}

// The scroll bars that the window needs at its size, with the picture as far scrolled as there is something to show
void WinLegacyDisplay::SetBars (HWND hWnd)
{
  const RenderRoom      room = RoomFor (hWnd, m_Window.Dpi, NULL) ;
  const bool            placing = m_Window.Placing ;
  RECT                  rect ;

  GetWindowRect (hWnd, &rect) ;
  BarsNeeded (rect.right - rect.left - room.Frame.left - room.Frame.right, rect.bottom - rect.top - room.Frame.top - room.Frame.bottom,
              ShownWidth (), ShownHeight (), room, &m_Window.Across, &m_Window.Down) ;
  // a bar that comes or goes gives the client area another size: WM_SIZE says so before the call returns
  m_Window.Placing = true ;
  SetScrollRange (hWnd, SB_HORZ, 0, m_Window.Across ? 1 : 0, false) ;
  SetScrollRange (hWnd, SB_VERT, 0, m_Window.Down ? 1 : 0, false) ;
  GetClientRect (hWnd, &rect) ;
  if (m_Window.Across)
    SetScrollRange (hWnd, SB_HORZ, 0, MAX (1, ShownWidth () - rect.right), false) ;
  if (m_Window.Down)
    SetScrollRange (hWnd, SB_VERT, 0, MAX (1, ShownHeight () - rect.bottom), false) ;
  m_Window.Placing = placing ;
  m_Window.XOffset = MAX (0, MIN (m_Window.XOffset, ShownWidth () - rect.right)) ;
  m_Window.YOffset = MAX (0, MIN (m_Window.YOffset, ShownHeight () - rect.bottom)) ;
  SetScrollPos (hWnd, SB_HORZ, m_Window.XOffset, true) ;
  SetScrollPos (hWnd, SB_VERT, m_Window.YOffset, true) ;
}

// the window scrolled to this place of the shown picture, or as near to it as there is something to show
void WinLegacyDisplay::ScrollTo (int x, int y)
{
  const HWND            hWnd = m_Handle ;
  RECT                  rect ;

  if (hWnd == NULL || IsZoomed (hWnd) || !GetClientRect (hWnd, &rect))
    return ;
  const int dx = MAX (0, MIN (x, ShownWidth () - rect.right)) - m_Window.XOffset ;
  const int dy = MAX (0, MIN (y, ShownHeight () - rect.bottom)) - m_Window.YOffset ;
  if (dx == 0 && dy == 0)
    return ;
  m_Window.XOffset += dx ;
  m_Window.YOffset += dy ;
  m_Window.Part = PartScrolled (m_Window.Part, GetWidth (), GetHeight (), m_Window.Zoom, dx, dy) ;
  SetScrollPos (hWnd, SB_HORZ, m_Window.XOffset, true) ;
  SetScrollPos (hWnd, SB_VERT, m_Window.YOffset, true) ;
  // A line's scroll: ScrollWindow moves the child windows too, and the HDR presenter's must stay over the client area (a
  // flip-model swap chain's window is not to be scrolled): the presenter draws the picture at its new place.
  if (abs (dx) + abs (dy) > 1 || HdrPresenting (hWnd))
    InvalidateRect (hWnd, NULL, false) ;
  else
    ScrollWindow (hWnd, -dx, -dy, NULL, NULL) ;
  // Another pixel is under the mouse, which has not moved: the title is to name that one. (When a zoom moves the window, Windows
  // itself says where the mouse is.)
  const DWORD           message = GetMessagePos () ;
  POINT                 pt = { GET_X_LPARAM (message), GET_Y_LPARAM (message) } ;
  m_LastMouseX = m_LastMouseY = -1 ;
  if (GetCapture () == NULL && WindowFromPoint (pt) == hWnd && ScreenToClient (hWnd, &pt) && PtInRect (&rect, pt))
    PostMessage (hWnd, WM_MOUSEMOVE, 0, MAKELPARAM (pt.x, pt.y)) ;
}

// How large the user can make the window: all of the picture and the frame, and beside that a scroll bar that is there for the
// other direction
POINT WinLegacyDisplay::LargestSize (HWND hWnd)
{
  const RenderRoom      room = RoomFor (hWnd, m_Window.Dpi, NULL) ;
  POINT                 size ;

  size.x = ShownWidth () + room.Frame.left + room.Frame.right + (m_Window.Down ? room.BarWidth : 0) ;
  size.y = ShownHeight () + room.Frame.top + room.Frame.bottom + (m_Window.Across ? room.BarHeight : 0) ;
  return (size) ;
}

// the window as a zoom wants it, in one step, and painted when it is there
void WinLegacyDisplay::PlaceWindow (HWND hWnd, const RenderPlace& Place, int Dpi)
{
  const RECT&           r = Place.Window ;
  const bool            placing = m_Window.Placing ;
  WINDOWPLACEMENT       wp = { sizeof (wp) } ;

  // (if this brings it to a monitor of another scale, WM_DPICHANGED comes before SetWindowPos () returns, and begins with these)
  m_Window.Dpi = Dpi ;
  m_Window.Size.cx = r.right - r.left ;
  m_Window.Size.cy = r.bottom - r.top ;
  m_Window.Zoom = Place.Zoom ;
  m_Window.Part = Place.Part ;
  m_Window.Across = Place.Across ;
  m_Window.Down = Place.Down ;
  m_Window.XOffset = Place.XOffset ;
  m_Window.YOffset = Place.YOffset ;
  m_Window.Placing = true ;
  SetWindowLong (hWnd, GWL_STYLE, (GetWindowLong (hWnd, GWL_STYLE) & ~(WS_HSCROLL | WS_VSCROLL)) |
                                  (Place.Across ? WS_HSCROLL : 0) | (Place.Down ? WS_VSCROLL : 0)) ;
  if (IsZoomed (hWnd) && GetWindowPlacement (hWnd, &wp))
  {
    // no longer maximized: it goes to its new place at once, not by way of the one that it had before
    const POINT origin = WorkspaceOrigin (r) ;
    wp.rcNormalPosition = r ;
    OffsetRect (&wp.rcNormalPosition, -origin.x, -origin.y) ;
    wp.flags = 0 ;
    wp.showCmd = SW_SHOWNOACTIVATE ;
    SetWindowPlacement (hWnd, &wp) ;
  }
  SetWindowPos (hWnd, NULL, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS | SWP_FRAMECHANGED) ;
  SetBars (hWnd) ;
  m_Window.Placing = placing ;
  GetWindowRect (hWnd, &m_Window.ZoomedTo) ;
  SizeChanged (m_Window, hWnd) ;
  // another pixel can be under the mouse, which has not moved in the window
  m_LastMouseX = m_LastMouseY = -1 ;
  InvalidateRect (hWnd, NULL, false) ;
  UpdateWindow (hWnd) ;
}

// the window as it must be at another scale to show what it shows, or will again when it is no longer maximized
RenderPlace WinLegacyDisplay::PlaceAtScale (int Dpi)
{
  RenderPlace           now = PlaceNow (m_Window, m_Handle) ;

  // (its size is the one that was made for its scale until now: Windows can have changed it since)
  now.Window.right = now.Window.left + m_Window.Size.cx ;
  now.Window.bottom = now.Window.top + m_Window.Size.cy ;
  return (PlaceScaled (GetWidth (), GetHeight (), now, RoomFor (m_Handle, m_Window.Dpi, NULL), RoomFor (m_Handle, Dpi, NULL))) ;
}

// The window is at this scale from now on, with its corner here.
void WinLegacyDisplay::TakeScale (int Dpi, int Left, int Top)
{
  static bool           following = false ;
  // where a zoom has put it: that is no place to remember, and an attached window stays there until the main window moves
  const bool            zoomed = m_Window.Placing || !IsRectEmpty (&m_Window.ZoomedTo) ;
  RenderPlace           place = PlaceAtScale (Dpi) ;

  OffsetRect (&place.Window, Left - place.Window.left, Top - place.Window.top) ;
  PlaceWindow (m_Handle, place, Dpi) ;
  m_Window.Largest = LargestSize (m_Handle) ;       // (it can be that the user is moving it)
  if (zoomed)
    return ;
  SetRectEmpty (&m_Window.ZoomedTo) ;
  m_Window.Left = Left ;
  m_Window.Top = Top ;
  // The distance to a main window at its right has changed with its width. (Once: at the edge between two monitors that could bring
  // the window back to the other one.)
  if (!following)
  {
    following = true ;
    Follow (m_Window, m_Handle, !MainMoves) ;
    following = false ;
  }
}

// The scale can have changed while the window was maximized, minimized or hidden: it is made right for that when it comes back.
void WinLegacyDisplay::CatchUpWithScale (void)
{
  const int             dpi = DpiForWindowOrSystem (m_Handle) ;
  RECT                  rect ;

  if (dpi == m_Window.Dpi || m_Window.Placing || IsZoomed (m_Handle) || IsIconic (m_Handle))
    return ;
  GetWindowRect (m_Handle, &rect) ;
  TakeScale (dpi, rect.left, rect.top) ;
}

// Another zoom. If At, on the screen, is in the window, the pixel there stays there, and the window moves; without such a point
// it keeps its corner. A maximized window becomes a normal one.
void WinLegacyDisplay::SetZoom (double Zoom, const POINT *At)
{
  const HWND            hWnd = m_Handle ;
  const int             dpi = DpiForWindowOrSystem (hWnd) ;
  RECT                  rect ;

  if (hWnd == NULL || !IsWindowVisible (hWnd) || IsIconic (hWnd))
    return ;
  GetWindowRect (hWnd, &rect) ;
  if (At != NULL && !PtInRect (&rect, *At))
    At = NULL ;
  GetClientRect (hWnd, &rect) ;
  MapWindowPoints (hWnd, NULL, reinterpret_cast<POINT *> (&rect), 2) ;
  PlaceWindow (hWnd, m_Window.Zooms.Next (GetWidth (), GetHeight (), PlaceNow (m_Window, hWnd), IsZoomed (hWnd) != 0, rect, At, Zoom, RoomFor (hWnd, dpi, At)), dpi) ;
  m_Window.Zooms.Done (PlaceNow (m_Window, hWnd)) ;
  Title () ;
}

bool WinLegacyDisplay::CanZoom (int id)
{
  const double          zoom = ZoomNow () ;
  const bool            maximized = IsZoomed (m_Handle) != 0 ;

  switch (id)
  {
    case CM_PICTUREZOOMIN :
    case CM_PICTUREZOOMOUT :
         return (NextZoom (zoom, id == CM_PICTUREZOOMIN) != zoom) ;

    case CM_PICTUREACTUALSIZE :
         return (maximized || zoom != 1.0) ;

    case CM_PICTUREFIT :
         return (maximized || m_Window.Across || m_Window.Down || zoom != ScreenZoom ()) ;
  }
  return (false) ;
}

void WinLegacyDisplay::Command (int id)
{
  if (m_Handle == NULL || Dragging () || !CanZoom (id))
    return ;
  switch (id)
  {
    case CM_PICTUREZOOMIN :
    case CM_PICTUREZOOMOUT :
         SetZoom (NextZoom (ZoomNow (), id == CM_PICTUREZOOMIN), NULL) ;
         break ;

    case CM_PICTUREACTUALSIZE :
         SetZoom (1.0, NULL) ;
         break ;

    case CM_PICTUREFIT :
         ShowWhole () ;
         break ;
  }
}

// WM_KEYDOWN: Ctrl with plus, minus or 0 zooms, the arrows scroll. False for any other key.
bool WinLegacyDisplay::ViewKey (unsigned Key)
{
  int                   id = 0 ;
  RECT                  rect ;

  if (GetKeyState (VK_CONTROL) < 0)
  {
    if (Key == VK_OEM_PLUS || Key == VK_ADD)
      id = CM_PICTUREZOOMIN ;
    else if (Key == VK_OEM_MINUS || Key == VK_SUBTRACT)
      id = CM_PICTUREZOOMOUT ;
    else if (Key == '0' || Key == VK_NUMPAD0)
      id = CM_PICTUREACTUALSIZE ;
    // (with Alt as well it is AltGr, and a character)
    if (id == 0 || GetKeyState (VK_MENU) < 0)
      return (false) ;
    Command (id) ;
    return (true) ;
  }
  if (Key != VK_LEFT && Key != VK_RIGHT && Key != VK_UP && Key != VK_DOWN)
    return (false) ;
  if (!Dragging () && GetClientRect (m_Handle, &rect))
    ScrollTo (m_Window.XOffset + (Key == VK_RIGHT ? rect.right / 8 : Key == VK_LEFT ? -rect.right / 8 : 0),
              m_Window.YOffset + (Key == VK_DOWN ? rect.bottom / 8 : Key == VK_UP ? -rect.bottom / 8 : 0)) ;
  return (true) ;
}

// WM_MOUSEWHEEL: with Ctrl it zooms at the point At of the screen, without it scrolls, with Shift sideways. A touchpad reports
// many small turns, which are added up.
void WinLegacyDisplay::Wheel (int Turns, unsigned Keys, POINT At)
{
  RECT                  rect ;

  if (Dragging () || !GetClientRect (m_Handle, &rect))
    return ;
  if ((Keys & MK_CONTROL) != 0)
  {
    double zoom = ZoomNow () ;
    m_Window.WheelTurns = (m_Window.WheelTurns < 0) == (Turns < 0) ? m_Window.WheelTurns + Turns : Turns ;
    for (int i = abs (m_Window.WheelTurns) / WHEEL_DELTA ; i > 0 ; i--)
      zoom = NextZoom (zoom, Turns > 0) ;
    m_Window.WheelTurns %= WHEEL_DELTA ;
    if (zoom != ZoomNow ())
      SetZoom (zoom, &At) ;
    return ;
  }
  // a whole turn is an eighth of the window
  const bool sideways = (Keys & MK_SHIFT) != 0 ;
  m_Window.WheelPixels -= Turns * (sideways ? rect.right : rect.bottom) ;
  const int pixels = m_Window.WheelPixels / (8 * WHEEL_DELTA) ;
  m_Window.WheelPixels %= 8 * WHEEL_DELTA ;
  ScrollTo (m_Window.XOffset + (sideways ? pixels : 0), m_Window.YOffset + (sideways ? 0 : pixels)) ;
}

// the right-click menu, at a point of the client area; what the zoom cannot do is gray
void WinLegacyDisplay::ContextMenu (POINT pt)
{
  HMENU                 menu = ClickMenuNow (CM_CLICKRENDER) ;

  for (int id : { CM_PICTUREZOOMIN, CM_PICTUREZOOMOUT, CM_PICTUREACTUALSIZE, CM_PICTUREFIT })
    SetClickEntry (menu, id, CanZoom (id)) ;
  ClientToScreen (m_Handle, &pt) ;
  ShowClickMenu (menu, pt) ;
}

// All of the picture, as large as the screen has room for: also when the user had made the window smaller than it
void WinLegacyDisplay::ShowWhole (void)
{
  const HWND            hWnd = m_Handle ;
  const int             dpi = DpiForWindowOrSystem (hWnd) ;

  if (hWnd == NULL || !IsWindowVisible (hWnd) || IsIconic (hWnd))
    return ;
  const RenderPlace now = PlaceNow (m_Window, hWnd) ;
  const ZoomPoint middle = { false, { now.Window.left, now.Window.top }, GetWidth () / 2.0, GetHeight () / 2.0 } ;
  PlaceWindow (hWnd, PlaceZoomed (GetWidth (), GetHeight (), WholePart (GetWidth (), GetHeight ()), ScreenZoom (), middle, RoomFor (hWnd, dpi, NULL)), dpi) ;
  m_Window.Zooms.Forget () ;
  Title () ;
}

////////////////////////////////////////////////////////////////////////////////////////
//
// Real-time raytracing (+RTR): frames from a mailbox
//
// The back end puts each finished frame into the mailbox of the render, in place of the newest one there, and calls
// FramePublished() on a render thread. That only posts RENDER_FRAME_MESSAGE to the main window, and only when no
// message is on its way (m_FrameSignalled): the render threads never wait for the window and never fill its queue. On
// the UI thread, FrameMessage() takes the newest frame, converts it into the window's picture (the bitmap the 8-bit
// calls fill, so zoom, scroll and the rest work as before) and into the shared display buffer of +SM, and paints it
// at once: one conversion per paint. The next frame is due a refresh of the monitor later, so frames are shown no
// faster than the monitor refreshes; frames finished in between are dropped. Till shortly before that time the flag
// stays set (no messages) and a one-shot timer brings the UI thread back; from then on the next frame finished posts a
// message again, and the first that comes at or after the due time shows the newest frame. Windows' timers come in
// steps of 10 to 16 ms, too coarse to meet a refresh on their own; a timer for the due time still covers a render
// that finishes no frame by then, and is all that is used while the user's input waits (a timer comes after input,
// a posted message before it). When the render no longer runs, the picture stays as it was last shown.
//
////////////////////////////////////////////////////////////////////////////////////////

// the refresh interval of a monitor, in performance counter ticks (60 Hz where Windows gives no rate)
static LONGLONG RefreshInterval (HMONITOR monitor)
{
  MONITORINFOEX         mi ;
  DEVMODE               dm ;
  DWORD                 hz = 0 ;

  mi.cbSize = sizeof (mi) ;
  memset (&dm, 0, sizeof (dm)) ;
  dm.dmSize = sizeof (dm) ;
  if (monitor != NULL && GetMonitorInfo (monitor, &mi) && EnumDisplaySettings (mi.szDevice, ENUM_CURRENT_SETTINGS, &dm))
    hz = dm.dmDisplayFrequency ;
  // 0 and 1 stand for the hardware's default rate
  if (hz <= 1)
    hz = 60 ;
  return (CounterFrequency / hz) ;
}

static VOID CALLBACK FrameTimerProc (HWND, UINT, UINT_PTR id, DWORD)
{
  KillTimer (NULL, id) ;
  if (id == FrameTimer)
    FrameTimer = 0 ;
  WinLegacyDisplay::FrameMessage () ;
}

// the UI thread: the frame message handler again after so many performance counter ticks (at least the shortest
// interval Windows' timers have), in place of any time set before
static void SetFrameTimer (LONGLONG ticks)
{
  if (FrameTimer != 0)
    KillTimer (NULL, FrameTimer) ;
  FrameTimer = SetTimer (NULL, 0, (UINT) ((ticks * 1000 + CounterFrequency - 1) / CounterFrequency), FrameTimerProc) ;
  if (FrameTimer == 0)
    PostMessage (main_window, RENDER_FRAME_MESSAGE, 0, 0) ;
}

bool WinLegacyDisplay::WantsFrameMailbox()
{
  return (true) ;
}

// The worker thread, before a real-time render starts (after Initialise()). The mailbox is kept as long as this
// display is: the picture of the last frame stays after the render.
void WinLegacyDisplay::AttachFrameMailbox(const shared_ptr<pov_base::FrameMailbox>& mailbox)
{
  shared_ptr<std::vector<RGBA8> > frame ;
  LARGE_INTEGER                   frequency ;

  if (CounterFrequency == 0 && QueryPerformanceFrequency (&frequency))
    CounterFrequency = frequency.QuadPart ;
  // the mailbox's frames are of the size of the display (both are the view's); without memory for the 8-bit frame
  // the frames are taken but not shown
  if (mailbox->GetWidth () == GetWidth () && mailbox->GetHeight () == GetHeight ())
  {
    try
    {
      frame.reset (new std::vector<RGBA8> (size_t (GetWidth ()) * GetHeight ())) ;
    }
    catch (std::bad_alloc&)
    {
      frame.reset () ;
    }
  }

  std::lock_guard<std::mutex> lock (FrameLock) ;
  if (m_Mailbox != nullptr)
    m_Mailbox->SetNotify (nullptr, nullptr) ;
  m_Mailbox = mailbox ;
  m_Frame = frame ;
  m_FrameSignalled = 0 ;
  m_FramesEnded = false ;
  m_LastSerial = m_FramesShown = m_FramesDropped = m_FramesDisorder = 0 ;
  m_NextFrameDue = 0 ;
  MailboxDisplay = this ;
  m_Mailbox->SetNotify (FramePublished, this) ;
}

// The display goes: after SetNotify (nullptr, nullptr) the notify function is not running and is not called again.
void WinLegacyDisplay::DetachFrameMailbox(void)
{
  std::lock_guard<std::mutex> lock (FrameLock) ;
  if (MailboxDisplay == this)
    MailboxDisplay = NULL ;
  if (m_Mailbox != nullptr)
  {
    m_Mailbox->SetNotify (nullptr, nullptr) ;
    m_Mailbox.reset () ;
  }
}

// The mailbox's notify function: a frame finished (on a render thread, the others waiting for it) or the mailbox
// closed (on the back end's thread, for which the UI thread may be waiting). The mailbox is locked: a message is
// posted, if none is on its way, and nothing else is done.
void WinLegacyDisplay::FramePublished(void *Context)
{
  WinLegacyDisplay *p = static_cast<WinLegacyDisplay *> (Context) ;

  if (InterlockedExchange (&p->m_FrameSignalled, 1) == 0)
    if (!PostMessage (main_window, RENDER_FRAME_MESSAGE, 0, 0))
      InterlockedExchange (&p->m_FrameSignalled, 0) ;
}

// Under the frame lock: this display takes no more frames. The picture stays as it was last shown; if a real-time
// render's frames were coming to it, the UI thread is asked to make the counters final.
void WinLegacyDisplay::EndFrames(void)
{
  if (m_FramesEnded)
    return ;
  m_FramesEnded = true ;
  if (MailboxDisplay == this && InterlockedExchange (&m_FrameSignalled, 1) == 0)
    if (!PostMessage (main_window, RENDER_FRAME_MESSAGE, 0, 0))
      InterlockedExchange (&m_FrameSignalled, 0) ;
}

// vfe is about to unmap this display's shared display buffer (+SM): the render, or a frame of an animation, has
// ended in whatever way, or the session is going. It calls this on its worker thread, once for each mapping, and
// unmaps when this returns. The UI thread writes to that buffer in two places, both under the frame lock: a real-time
// render's frames (TakeNewFrame()), never once m_FramesEnded is set, and Clear(), never once m_SharedBufferGoing is
// set. So taking the lock here lets a write that is going on finish, and setting the flags under it means that none
// follows. Nothing here waits for the UI thread. (A display that is destroyed with the buffer still mapped does not
// come here: its destructor's DetachFrameMailbox() stops the frames, and nothing clears a display that is going.)
void WinLegacyDisplay::SharedBufferUnmapping()
{
  std::lock_guard<std::mutex> lock (FrameLock) ;
  m_SharedBufferGoing = true ;
  EndFrames () ;
}

// The render no longer runs: the UI thread calls this when Stop is chosen, so that the picture stops changing at
// once. (However else a render ends, its frames end when the display finds its mailbox closed, in TakeNewFrame(), or
// when vfe unmaps the shared display buffer.) Detach (when the main window goes): no more messages, and the counters
// go.
void WinLegacyDisplay::FramesEnd(bool Detach)
{
  static const char *names [] = { "PovRTR.Rendered", "PovRTR.Shown", "PovRTR.Dropped", "PovRTR.Disorder",
                                  "PovRTR.ConvertUs", "PovRTR.EncodeUs", "PovRTR.IntervalUs" } ;
  std::lock_guard<std::mutex> lock (FrameLock) ;
  WinLegacyDisplay *p = MailboxDisplay ;

  if (Detach)
  {
    if (p != NULL)
    {
      p->m_FramesEnded = true ;
      if (p->m_Mailbox != nullptr)
        p->m_Mailbox->SetNotify (nullptr, nullptr) ;
    }
    for (size_t i = 0 ; i < sizeof (names) / sizeof (names [0]) ; i++)
      RemoveProp (main_window, names [i]) ;
    return ;
  }
  if (p != NULL)
    p->EndFrames () ;
}

// The UI thread: a frame message, or the timer for the next frame due.
void WinLegacyDisplay::FrameMessage(void)
{
  FrameTaken            taken ;

  taken.Paint = NULL ;
  taken.Width = taken.Height = 0 ;
  {
    std::lock_guard<std::mutex> lock (FrameLock) ;
    if (MailboxDisplay == NULL || !MailboxDisplay->TakeNewFrame (&taken))
      return ;
  }

  // outside the lock, since painting and the GUI extensions may do anything; the window and the frame given to the
  // extensions go only on this thread
  if (taken.Paint != NULL)
    UpdateWindow (taken.Paint) ;
  if (taken.Pixels != nullptr)
    ExternalDisplayPlotBlock (0, 0, int (taken.Width) - 1, int (taken.Height) - 1, &(*taken.Pixels) [0]) ;
}

// Under the frame lock, on the UI thread: the newest frame taken and put into the picture, unless the render no longer
// runs, nothing new has been finished, or the next frame is not due yet (WaitForDue() then brings the UI thread back).
// True when a frame was taken.
bool WinLegacyDisplay::TakeNewFrame(FrameTaken *Taken)
{
  LARGE_INTEGER         now ;
  LARGE_INTEGER         done ;
  unsigned              serial = 0 ;

  if (m_Mailbox == nullptr)
  {
    InterlockedExchange (&m_FrameSignalled, 0) ;
    return (false) ;
  }
  if (m_FramesEnded)
  {
    // the counters made final; until the back end has closed the mailbox frames may still be finished, and the
    // closing posts one more message
    InterlockedExchange (&m_FrameSignalled, 0) ;
    FrameCounters () ;
    return (false) ;
  }
  QueryPerformanceCounter (&now) ;
  // (a millisecond early is in time: a timer that fires a little early would otherwise wait a whole step of its own)
  if (now.QuadPart + CounterFrequency / 1000 < m_NextFrameDue)
  {
    WaitForDue (m_NextFrameDue - now.QuadPart) ;
    return (false) ;
  }
  // (asked before the frame is taken: a mailbox that was closed then gets no frame after the one taken now)
  bool closed = m_Mailbox->IsClosed () ;
  const pov_base::RGBAFloat *frame = m_Mailbox->TakeFrame (&serial) ;
  if (frame == nullptr && closed)
  {
    // the back end has finished with the mailbox and its last frame has been shown: this render's frames have ended,
    // however the render ended. (The closing of the mailbox posts a message, which is what brings the UI thread here.)
    InterlockedExchange (&m_FrameSignalled, 0) ;
    m_FramesEnded = true ;
    FrameCounters () ;
    return (false) ;
  }
  if (frame == nullptr)
  {
    // nothing new: the next frame finished posts a message. One finished since TakeFrame() looked could not.
    InterlockedExchange (&m_FrameSignalled, 0) ;
    if (m_Mailbox->GetFrameCount () != m_LastSerial && InterlockedExchange (&m_FrameSignalled, 1) == 0)
      SetFrameTimer (0) ;
    return (false) ;
  }

  if (serial > m_LastSerial)
    m_FramesDropped += serial - m_LastSerial - 1 ;
  else
    m_FramesDisorder++ ;
  m_LastSerial = serial ;
  m_FramesShown++ ;

  // the picture the 8-bit calls would have drawn (the same gamma and dither), in the window's bitmap and the shared
  // display buffer
  if (m_Frame != nullptr)
  {
    RGBA8 *pixels = &(*m_Frame) [0] ;
    m_Mailbox->EncodeRGBA8 (frame, reinterpret_cast<unsigned char *> (pixels)) ;
    QueryPerformanceCounter (&done) ;
    m_EncodeMicroseconds = (unsigned) ((done.QuadPart - now.QuadPart) * 1000000 / CounterFrequency) ;
    if (m_BitmapSurface != NULL)
    {
      for (unsigned int y = 0 ; y < GetHeight () ; y++)
        for (unsigned int x = 0 ; x < GetWidth () ; x++)
          SetPixel (x, y, pixels++) ;
      DrawnLocked () ;                              // (FrameMessage() holds the frame lock)
      PictureChanges++ ;
      if (m_Handle != NULL)
      {
        InvalidateRect (m_Handle, NULL, false) ;
        Taken->Paint = m_Handle ;
      }
    }
    SharedBufferDrawPixelBlock (0, 0, GetWidth () - 1, GetHeight () - 1, &(*m_Frame) [0]) ;
    Taken->Pixels = m_Frame ;
    Taken->Width = GetWidth () ;
    Taken->Height = GetHeight () ;
  }
  // the frame as floats, for the HDR presenter, which shows it when the window is painted
  std::shared_ptr<HdrPicture> floats ;
  {
    std::lock_guard<std::mutex> lock (PictureLock) ;
    floats = m_Floats ;
  }
  if (floats != nullptr && floats->Width == m_Mailbox->GetWidth () && floats->Height == m_Mailbox->GetHeight ())
  {
    floats->PutFrame (reinterpret_cast<const float *> (frame), UseAlpha) ;
    if (m_Handle != NULL)
    {
      InvalidateRect (m_Handle, NULL, false) ;
      Taken->Paint = m_Handle ;
    }
  }
  QueryPerformanceCounter (&done) ;
  m_ConvertMicroseconds = (unsigned) ((done.QuadPart - now.QuadPart) * 1000000 / CounterFrequency) ;

  // the next frame is due a refresh later: counted from when this one was due, so that late steps even out, or from
  // now when the window has fallen behind by more than a refresh
  HMONITOR monitor = MonitorFromWindow (m_Handle != NULL ? m_Handle : main_window, MONITOR_DEFAULTTONEAREST) ;
  if (monitor != m_FrameMonitor || m_FrameInterval == 0)
  {
    m_FrameMonitor = monitor ;
    m_FrameInterval = RefreshInterval (monitor) ;
  }
  if (now.QuadPart - m_NextFrameDue > m_FrameInterval)
    m_NextFrameDue = now.QuadPart ;
  m_NextFrameDue += m_FrameInterval ;
  // a big frame can take longer than a refresh to put into the picture: the next then waits as long again, so that
  // the UI thread spends no more than half its time on frames and the rest of the program stays responsive
  LONGLONG took = done.QuadPart - now.QuadPart ;
  if (took > m_FrameInterval && m_NextFrameDue < done.QuadPart + took)
    m_NextFrameDue = done.QuadPart + took ;
  QueryPerformanceCounter (&now) ;
  WaitForDue (m_NextFrameDue > now.QuadPart ? m_NextFrameDue - now.QuadPart : 0) ;
  FrameCounters () ;
  return (true) ;
}

// Under the frame lock, on the UI thread: the next frame is due in so many performance counter ticks. Till a timer
// step before then the message flag is set (no messages) and the timer comes back; within that step the timer is set
// for the due time, and the next frame finished posts a message again, unless input is waiting.
void WinLegacyDisplay::WaitForDue(LONGLONG Ticks)
{
  LONGLONG step = CounterFrequency * USER_TIMER_MINIMUM / 1000 ;

  if (Ticks > step)
  {
    InterlockedExchange (&m_FrameSignalled, 1) ;
    SetFrameTimer (Ticks - step) ;
    return ;
  }
  SetFrameTimer (Ticks) ;
  if (HIWORD (GetQueueStatus (QS_INPUT)) == 0)
    InterlockedExchange (&m_FrameSignalled, 0) ;
}

// For test tools: the frames of the real-time render so far, as window properties of the main window (the frames
// finished after the last one taken count as dropped)
void WinLegacyDisplay::FrameCounters(void)
{
  unsigned rendered = m_Mailbox->GetFrameCount () ;
  unsigned dropped = m_FramesDropped + (rendered > m_LastSerial ? rendered - m_LastSerial : 0) ;

  SetProp (main_window, "PovRTR.Rendered", (HANDLE) (UINT_PTR) rendered) ;
  SetProp (main_window, "PovRTR.Shown", (HANDLE) (UINT_PTR) m_FramesShown) ;
  SetProp (main_window, "PovRTR.Dropped", (HANDLE) (UINT_PTR) dropped) ;
  SetProp (main_window, "PovRTR.Disorder", (HANDLE) (UINT_PTR) m_FramesDisorder) ;
  SetProp (main_window, "PovRTR.ConvertUs", (HANDLE) (UINT_PTR) m_ConvertMicroseconds) ;
  SetProp (main_window, "PovRTR.EncodeUs", (HANDLE) (UINT_PTR) m_EncodeMicroseconds) ;
  SetProp (main_window, "PovRTR.IntervalUs", (HANDLE) (UINT_PTR) (CounterFrequency != 0 ? m_FrameInterval * 1000000 / CounterFrequency : 0)) ;
}

// The UI thread: a status text from vfe, before it is shown. While a real-time render's frames are taken from a
// mailbox, its frame rate ("Rendered 1234 frames over 5 seconds (246.8 FPS)") is followed by the rate the window shows
// them at, counted over the same time.
void WinLegacyDisplay::FrameStatus(char *Text, size_t Size)
{
  std::lock_guard<std::mutex> lock (FrameLock) ;

  if (MailboxDisplay == NULL || MailboxDisplay->m_FramesEnded)
    return ;
  size_t length = strlen (Text) ;
  if (length < 5 || strcmp (Text + length - 5, " FPS)") != 0)
    return ;
  double seconds = MailboxDisplay->m_Session->GetElapsedTime () / 1000.0 ;
  if (seconds > 0)
    _snprintf_s (Text + length - 1, Size - (length - 1), _TRUNCATE, ", %.1f shown)", MailboxDisplay->m_FramesShown / seconds) ;
}

void WinLegacyDisplay::InvalidatePixelBlock(unsigned int x1, unsigned int y1, unsigned int x2, unsigned int y2)
{
  PictureChanges++ ;
  if (m_Handle != NULL && !IsIconic (m_Handle))
  {
    const RECT  rect = ViewBlock (View (), GetWidth(), GetHeight(), x1, y1, x2, y2) ;

    InvalidateRect (m_Handle, &rect, false) ;
  }
}

// the picture has changed, for the text that it is shown behind: a render's (that of a file is never shown there)
void WinLegacyDisplay::PictureChanged (void)
{
  if (IsRender ())
    PictureChanges++ ;
}

void WinLegacyDisplay::Clear()
{
  {
    // the UI thread clears the previous render's display before the next render starts (display_cleanup()), which
    // can be while vfe's worker thread unmaps that display's shared display buffer: so under the lock that
    // SharedBufferUnmapping() takes, and not once it has been called
    std::lock_guard<std::mutex> lock (FrameLock) ;
    if (!m_SharedBufferGoing)
      SharedBufferClear();
    // no render's pixels from here on: no picture, until the first are drawn (and then a new generation)
    m_Drawn = false ;
    m_Counted = false ;
  }
  ClearFloats () ;
  if (m_BitmapSurface == NULL)
    return ;
  if (m_Depth8Bit)
  {
    for (int y = 0 ; y < m_Bitmap.header.biHeight ; y++)
    {
      for (int x = 0 ; x < m_Bitmap.header.biWidth ; x++)
      {
        int colour = (x & 8) == (y & 8) ? 0xff : 0xc0 ;
        unsigned char *p = BitmapRow (y) + x ;
        unsigned char dither = dither8x8 [((x & 7) << 3) | (y & 7)] ;
        *p = 20 + div51 [colour] + (mod51 [colour] > dither) +
                  mul6 [div51 [colour] + (mod51 [colour] > dither)] +
                  mul36 [div51 [colour] + (mod51 [colour] > dither)] ;
      }
    }
  }
  else
  {
    for (int y = 0 ; y < m_Bitmap.header.biHeight ; y++)
    {
      unsigned char *p = BitmapRow (y) ;
      for (int x = 0 ; x < m_Bitmap.header.biWidth ; x += 8)
      {
        if (x + 8 <= m_Bitmap.header.biWidth)
        {
          memset (p, (x & 8) == (y & 8) ? 0xff : 0xc0, 24) ;
          p += 24 ;
        }
        else
          memset (p, (x & 8) == (y & 8) ? 0xff : 0xc0, (m_Bitmap.header.biWidth - x) * 3) ;
      }
    }
  }
  PictureChanged () ;
  if (m_Handle != NULL)
    InvalidateRect (m_Handle, NULL, false) ;
}

bool WinLegacyDisplay::CopyPicture (std::vector<unsigned char> *Bits, int *Width, int *Height, unsigned *Generation)
{
  std::lock_guard<std::mutex> lock (FrameLock) ;
  WinLegacyDisplay *p = dynamic_cast<WinLegacyDisplay *> (GetLastRender ()) ;

  if (Generation != NULL)
    *Generation = (unsigned) PictureGeneration ;
  // a cleared bitmap that no render has drawn into since is no picture
  if (p == NULL || p->m_BitmapSurface == NULL || !p->m_Drawn)
    return (false) ;
  int w = p->m_Bitmap.header.biWidth ;
  int h = p->m_Bitmap.header.biHeight ;
  if (w <= 0 || h <= 0)
    return (false) ;
  // only asked whether there is one (Peek's menu item): nothing is copied
  if (Bits == NULL)
  {
    if (Width != NULL)
      *Width = w ;
    if (Height != NULL)
      *Height = h ;
    return (true) ;
  }
  size_t row = UnderlayRowBytes (w) ;
  try
  {
    Bits->resize (row * h) ;
  }
  catch (std::bad_alloc&)
  {
    return (false) ;
  }
  if (!p->m_Depth8Bit)
    memcpy (&(*Bits) [0], p->m_BitmapSurface, row * h) ;     // the same layout (m_BytesPerLine is row)
  else
  {
    for (int y = 0 ; y < h ; y++)
    {
      const unsigned char *in = p->m_BitmapSurface + (size_t) y * p->m_BytesPerLine ;
      unsigned char *out = &(*Bits) [(size_t) y * row] ;
      for (int x = 0 ; x < w ; x++, out += 3)
      {
        const RGBQUAD &c = p->m_Bitmap.colors [in [x]] ;
        out [0] = c.rgbBlue ;
        out [1] = c.rgbGreen ;
        out [2] = c.rgbRed ;
      }
    }
  }
  if (Width != NULL)
    *Width = w ;
  if (Height != NULL)
    *Height = h ;
  return (true) ;
}

unsigned WinLegacyDisplay::PictureChangeCount (void)
{
  return (PictureChanges) ;
}

unsigned WinLegacyDisplay::PictureGenerationCount (void)
{
  return ((unsigned) PictureGeneration) ;
}

void WinLegacyDisplay::SetCaption (LPCTSTR Caption)
{
  m_Window.Caption = Caption ;
  Title () ;
}

// (maximized, the picture is as large as there is room for: the title does not say how large)
void WinLegacyDisplay::Title (void)
{
  if (m_Handle != NULL)
    SetWindowText (m_Handle, ZoomTitle (m_Window.Caption, IsZoomed (m_Handle) ? 1.0 : m_Window.Zoom).c_str ()) ;
}

void WinLegacyDisplay::SetRenderState(bool IsRendering)
{
  if (m_Rendering != IsRendering)
  {
    m_Rendering = IsRendering;
    SetClassLongPtr (m_Handle, GCLP_HCURSOR, (LONG_PTR) LoadCursor (NULL, m_Rendering ? IDC_ARROW : IDC_CROSS)) ;
  }
}

// whether a drag in the render window, with Shift down or not, would select an area (and so the cross for a cursor)
bool WinLegacyDisplay::DragWouldSelect (bool shift)
{
  return ((m_SelectArea || RenderwinDragSelects != shift) && !m_Rendering && GetWidth () >= 2 && GetHeight () >= 2) ;
}

void WinLegacyDisplay::SelectArea (bool On)
{
  m_SelectArea = On ;
  if (!On && GetCapture () == m_Handle)
    ReleaseCapture () ;                         // WM_CAPTURECHANGED gives up the area that is being marked
}

LRESULT WinLegacyDisplay::WindowProc (UINT message, WPARAM wParam, LPARAM lParam)
{
  int                   oldMode ;
  int                   width;
  int                   height;
  HDC                   hdc ;
  RECT                  rect ;
  RECT                  pixels ;
  RenderView            view ;
  HPEN                  hpen ;
  char                  str [512] ;
  char                  *s ;
  bool                  maximized = IsZoomed (m_Handle) != 0 ;
  POINT                 pt ;
  POINT                 pts [5] ;
  int                   x1 ;
  int                   y1 ;
  int                   x2 ;
  int                   y2 ;
  MINMAXINFO            *pInfo ;
  PAINTSTRUCT           ps ;

  // only initialize these variables if we need to
  switch (message)
  {
    case WM_LBUTTONDOWN :
    case WM_LBUTTONUP :
    case WM_MOUSEMOVE :
         GetClientRect (m_Handle, &rect) ;
         view = View () ;
         pt.x = GET_X_LPARAM (lParam) ;
         pt.y = GET_Y_LPARAM (lParam) ;
  }

  switch (message)
  {
    case WM_SETFOCUS :
         // this will handle the annoying situation where another window is
         // in the z-order below the render window but above the main window.
         if (RenderwinIsChild)
           SetWindowPos (main_window, m_Handle, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) ;
         break ;

    case WM_CHAR :
         // a character typed here goes nowhere: the keyboard stays with this window until the user takes it away, so that
         // nothing gets into the text of a scene unseen
         return (0) ;

    case WM_CLOSE :
         if (!running_demo && !demo_mode && !benchmark_mode)
           FeatureNotify ("RenderwinClose",
                          "POV-Ray - Render Window",
                          "If you find that the render window gets in your way during "
                          "or after rendering, there are a number of options to control it.\n\n"
                          "Press F1 to learn more.",
                          "Render Window Menu",
                          true) ;
         SendMessage (main_window, WM_COMMAND, CM_RENDERCLOSE, 0L) ;
         return (0) ;

    case WM_SHOWWINDOW :
         // The main window comes back, and Windows shows what had gone with it: but not a window that has been closed or kept
         // hidden meanwhile. (Any other comes by RenderWindowWithMain () in any case.)
         if (wParam && lParam == SW_PARENTOPENING && !(IsRender () ? gWindows.RenderOnScreen () : gWindows.PictureOnScreen ()))
           return (0) ;
         break ;

    case WM_WINDOWPOSCHANGED :
         // it comes back, in whatever way (not all of them send WM_SHOWWINDOW)
         if ((((const WINDOWPOS *) lParam)->flags & SWP_SHOWWINDOW) != 0)
           CatchUpWithScale () ;
         break ;

    case WM_COMMAND :
         if (handle_main_command (wParam, lParam))
           return (0) ;
         break ;

    case WM_SETCURSOR :
         if (LOWORD (lParam) != HTCLIENT)
           break ;
         SetCursor (LoadCursor (NULL, DragWouldSelect (GetKeyState (VK_SHIFT) < 0) ? IDC_CROSS : IDC_ARROW)) ;
         return (TRUE) ;

    case WM_KEYDOWN :
    case WM_KEYUP :
         if (wParam == VK_ESCAPE)
         {
           // Esc ends a drag (WM_CAPTURECHANGED gives up the area being selected), and only that; without one it gives the
           // keyboard back to the editor
           if (message == WM_KEYDOWN)
           {
             if (GetCapture () == m_Handle)
               ReleaseCapture () ;
             else
               EditSetFocus () ;
           }
           return (0) ;
         }
         if (message == WM_KEYDOWN && ViewKey ((unsigned) wParam))
           return (0) ;
         // Shift changes what a drag would do: the cursor says so at once
         if (wParam == VK_SHIFT && GetCursorPos (&pt) && WindowFromPoint (pt) == m_Handle)
           SetCursor (LoadCursor (NULL, DragWouldSelect (message == WM_KEYDOWN) ? IDC_CROSS : IDC_ARROW)) ;
         break ;

    case WM_LBUTTONDOWN :
         if (!m_SelectArea && RenderwinDragSelects == ((wParam & MK_SHIFT) != 0))
         {
           // a drag that moves the window, once the mouse has gone far enough; a click stays a click
           m_Window.DragPending = true ;
           m_Window.DragFrom.x = (short) LOWORD (lParam) ;
           m_Window.DragFrom.y = (short) HIWORD (lParam) ;
           SetCapture (m_Handle) ;
           return (0) ;
         }
         if (m_Rendering)
         {
           FlashWindow (m_Handle, TRUE) ;
           MessageBeep (-1) ;
           FlashWindow (m_Handle, FALSE) ;
           return (0) ;
         }
         if (GetWidth() < 2 || GetHeight() < 2)
           return (0) ;
         // Ctrl with the selecting drag: a region kept on the command line
         m_RBand = 1 ;
         m_BandShown = false ;
         if ((wParam & MK_CONTROL) != 0)
           m_RBand++ ;
         m_RB1 = m_RB2 = ViewPoint (view, rect, pt) ;
         SetCapture (m_Handle) ;
         return (0) ;

    case WM_LBUTTONUP :
    case WM_MOUSEMOVE :
         if (m_Window.DragPending)
         {
           if (message == WM_LBUTTONUP)
           {
             // a click, not a drag: what a click did before (while rendering, it says no)
             m_Window.DragPending = false ;
             ReleaseCapture () ;
             if (m_Rendering)
             {
               FlashWindow (m_Handle, TRUE) ;
               MessageBeep (-1) ;
               FlashWindow (m_Handle, FALSE) ;
             }
             return (0) ;
           }
           if (abs ((short) LOWORD (lParam) - m_Window.DragFrom.x) <= GetSystemMetrics (SM_CXDRAG) &&
               abs ((short) HIWORD (lParam) - m_Window.DragFrom.y) <= GetSystemMetrics (SM_CYDRAG))
             return (0) ;
           // Windows' own move, as on the title bar, until the button is released. The move loop runs messages, so
           // this display may be gone when it returns: nothing of it is used after.
           m_Window.DragPending = false ;
           ReleaseCapture () ;
           HWND hWnd = m_Handle ;
           RECT before ;
           RECT after ;
           GetWindowRect (hWnd, &before) ;
           SendMessage (hWnd, WM_SYSCOMMAND, SC_MOVE | HTCAPTION, 0) ;
           if (IsWindow (hWnd) && GetWindowRect (hWnd, &after) && (after.left != before.left || after.top != before.top) &&
               !RenderwinDragSelects && !running_demo && !demo_mode && !benchmark_mode)
             FeatureNotify ("RenderwinDragMove",
                            "POV-Ray - Render Window",
                            ("Dragging in the render window now moves it, so that even a small one can be moved.\n\n"
                            "To select an area to render, hold Shift while you drag (Ctrl and Shift for a region kept on the "
                            "command line). To have a drag select an area again, see " + CommandPath (CM_PREFSRENDERWINDOW) + ".").c_str (),
                            "Render Window Menu",
                            true) ;
           return (0) ;
         }
         if (message == WM_MOUSEMOVE)
           if (pt.x == m_LastMouseX && pt.y == m_LastMouseY)
             return (0) ;
         m_LastMouseX = pt.x ;
         m_LastMouseY = pt.y ;
         if (m_RBand)
         {
           // with HDR the presenter draws the outline (GDI's drawing would be under its window); without, it is drawn
           // and taken away again with XOR, as always. m_BandShown says the outline is on the screen, so that WM_PAINT
           // can put it back over what it paints: a repaint between two moves used to leave a stale outline behind.
           bool hdr = HdrPresenting (m_Handle) ;
           hdc = hdr ? NULL : GetDC (m_Handle) ;
           hpen = NULL ;
           oldMode = 0 ;
           pts [0] = m_RB1 ;
           pts [1] = m_RB1 ;
           pts [1].x = m_RB2.x ;
           pts [2] = m_RB2 ;
           pts [3] = m_RB2 ;
           pts [3].x = m_RB1.x ;
           pts [4] = m_RB1 ;
           if (hdc != NULL)
           {
             hpen = CreatePen (PS_DOT, 1, RGB (192, 192, 192)) ;
             hpen = (HPEN) SelectObject (hdc, hpen) ;
             oldMode = SetROP2 (hdc, R2_XORPEN) ;
             Polyline (hdc, pts, 5) ;
           }
           m_RB2 = ViewPoint (view, rect, pt) ;
           pixels = ViewSelection (view, GetWidth(), GetHeight(), m_RB1, m_RB2) ;
           x1 = pixels.left ;
           y1 = pixels.top ;
           x2 = pixels.right ;
           y2 = pixels.bottom ;
           if (message != WM_LBUTTONUP)
           {
             sprintf (str, "%d,%d - %d,%d", x1, y1, x2, y2) ;
             SetCaption (str) ;
             pts [1].x = m_RB2.x ;
             pts [2] = m_RB2 ;
             pts [3] = m_RB2 ;
             pts [3].x = m_RB1.x ;
             m_BandShown = true ;
             if (hdc != NULL)
             {
               Polyline (hdc, pts, 5) ;
               SetROP2 (hdc, oldMode) ;
               DeleteObject (SelectObject (hdc, hpen)) ;
               ReleaseDC (m_Handle, hdc) ;
             }
             else
             {
               InvalidateRect (m_Handle, NULL, false) ;
               UpdateWindow (m_Handle) ;
             }
           }
           else
           {
             // the selection ends here: its kind is taken out of m_RBand first, so that WM_CAPTURECHANGED, which
             // ReleaseCapture() sends, does not take this for a drag that was cut short
             int kind = m_RBand ;
             m_RBand = 0 ;
             ReleaseCapture () ;
             m_BandShown = false ;
             if (hdc != NULL)
             {
               SetROP2 (hdc, oldMode) ;
               DeleteObject (SelectObject (hdc, hpen)) ;
               ReleaseDC (m_Handle, hdc) ;
             }
             else
             {
               InvalidateRect (m_Handle, NULL, false) ;
               UpdateWindow (m_Handle) ;
             }
             SetCaption ("Render Window") ;
             // the message boxes below run their own message loop, during which this display can
             // be destroyed (an auto-render starting, a second instance, a GUI extension). So take
             // what is needed from it now, and touch no member once a box has been shown.
             width = GetWidth() ;
             height = GetHeight() ;
             if (IsSelection (m_RB1, m_RB2))
             {
               EndSelectArea () ;
               sprintf (str, "Selection is %d,%d to %d,%d\n\n", x1, y1, x2, y2) ;
               if (kind == 1)
               {
                 strcat (str, "Press OK to render this region now.\n") ;
                 strcat (str, RenderwinDragSelects ? "(You may Ctrl-drag to set a permanent region next time)." :
                                                     "(You may Ctrl+Shift-drag to set a permanent region next time).") ;
                 if (MessageBox (main_window, str, "Render region", MB_OKCANCEL) == IDOK)
                 {
                   if (EditSaveModified (NULL) == 0)
                     return (true) ;
                   if (RegionStr [0])
                   {
                     if ((s = strstr (command_line, RegionStr)) != NULL)
                       strcpy (s, s + strlen (RegionStr)) ;
                     else if ((s = strstr (command_line, RegionStr + 1)) != NULL)
                       strcpy (s, s + strlen (RegionStr) - 1) ;
                     SendMessage (toolbar_cmdline, WM_SETTEXT, 0, (LPARAM) command_line) ;
                     RegionStr [0] = '\0' ;
                   }
                   strcpy (RegionStr, RegionOptions (pixels, width, height).c_str ()) ;
                   temp_render_region = true ;
                   start_rendering (false) ;
                   temp_render_region = false ;
                 }
               }
               else
               {
                 strcat (str, "Press OK to append this region to the command-line.\n") ;
                 if (MessageBox (main_window, str, "Render region", MB_OKCANCEL) == IDOK)
                 {
                   if (RegionStr [0])
                   {
                     if ((s = strstr (command_line, RegionStr)) != NULL)
                       strcpy (s, s + strlen (RegionStr)) ;
                     else if ((s = strstr (command_line, RegionStr + 1)) != NULL)
                       strcpy (s, s + strlen (RegionStr) - 1) ;
                     SendMessage (toolbar_cmdline, WM_SETTEXT, 0, (LPARAM) command_line) ;
                   }
                   strcpy (TempRegionStr, RegionOptions (pixels, width, height).c_str ()) ;
                   PostMessage (main_window, WM_COMMAND, CM_COMMANDLINE, 0) ;
                 }
               }
             }
           }
         }
         else
         {
           if (m_Rendering == false)
           {
             width = GetWidth();
             height = GetHeight();
             if (width > 1 && height > 1)
             {
               ViewPixel (view, width, height, pt, &pt) ;
               sprintf (str, "%d,%d [%.3f,%.3f]", pt.x, pt.y, (float) pt.x / (width - 1), (float) pt.y / (height - 1)) ;
               SetCaption (str) ;
             }
           }
         }
         return (0) ;

    case WM_CAPTURECHANGED :
         // the mouse capture went while a drag was going on (another window came to the front or took the capture, so
         // no WM_LBUTTONUP will come): a selection is given up and its outline taken away, by painting without it,
         // and a drag that had not yet begun to move the window is forgotten
         if ((HWND) lParam != m_Handle)
         {
           m_Window.DragPending = false ;
           if (m_RBand != 0)
           {
             m_RBand = 0 ;
             m_BandShown = false ;
             SetCaption ("Render Window") ;
             InvalidateRect (m_Handle, NULL, false) ;
           }
         }
         break ;

    case WM_DROPFILES :
         // (posted: a render that this starts can take the place of this window, which must have left its procedure by then)
         PostMessage (main_window, WM_DROPFILES, wParam, lParam) ;
         return (0) ;

    case WM_RBUTTONDOWN :
         pt.x = GET_X_LPARAM (lParam) ;
         pt.y = GET_Y_LPARAM (lParam) ;
         ContextMenu (pt) ;
         return (0) ;

    case WM_CONTEXTMENU :
         // From the mouse it is for the title bar and the scroll bars, which have menus of their own: in the client area the
         // button brings the menu up when it goes down.
         if (lParam != -1)
           break ;
         pt.x = pt.y = 0 ;
         ContextMenu (pt) ;
         return (0) ;

    case WM_MOUSEWHEEL :
         pt.x = GET_X_LPARAM (lParam) ;
         pt.y = GET_Y_LPARAM (lParam) ;
         Wheel (GET_WHEEL_DELTA_WPARAM (wParam), GET_KEYSTATE_WPARAM (wParam), pt) ;
         return (0) ;

    case WM_ENTERSIZEMOVE :
         m_Window.SizeMove = true ;
         m_Window.Moved = m_Window.Sized = false ;
         m_Window.Largest = LargestSize (m_Handle) ;
         break ;

    case WM_MOVING :
         m_Window.Moved = true ;
         break ;

    case WM_SIZING :
         m_Window.Sized = true ;
         break ;

    case WM_EXITSIZEMOVE :
         m_Window.SizeMove = false ;
         if (m_Window.Moved && !m_Window.Sized)
           m_Window.Attached = false ;              // the user put it somewhere else
         if (m_Window.Sized && !maximized)
         {
           // pulled so large that a scroll bar has gone: the room beside it goes too
           const POINT largest = LargestSize (m_Handle) ;
           GetWindowRect (m_Handle, &rect) ;
           if (rect.right - rect.left > largest.x || rect.bottom - rect.top > largest.y)
             SetWindowPos (m_Handle, NULL, 0, 0, MIN (rect.right - rect.left, largest.x), MIN (rect.bottom - rect.top, largest.y),
                           SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE) ;
         }
         break ;

    case WM_GETDPISCALEDSIZE :
         // it is being moved to a monitor of another scale: how large it will be there (Windows would change its size with the scale)
         if (maximized || IsIconic (m_Handle))
           break ;
         {
           const RECT there = PlaceAtScale ((int) wParam).Window ;
           ((SIZE *) lParam)->cx = there.right - there.left ;
           ((SIZE *) lParam)->cy = there.bottom - there.top ;
         }
         return (TRUE) ;

    case WM_DPICHANGED :
         // It is on a monitor of another scale, or its own has another one: Windows says where it is to be. (One that is not in its
         // normal size gets the size for that when it is again: CatchUpWithScale ().)
         {
           const RECT there = *(const RECT *) lParam ;
           if (maximized)
             SetWindowPos (m_Handle, NULL, there.left, there.top, there.right - there.left, there.bottom - there.top, SWP_NOZORDER | SWP_NOACTIVATE) ;
           else if (!IsIconic (m_Handle))
             TakeScale (HIWORD (wParam), there.left, there.top) ;
         }
         return (0) ;

    case WM_APP :
         // For tests, which have one monitor: what Windows does when the window comes to a monitor of another scale. It lets no other
         // program send these two messages. wParam: the scale; lParam: where the window's corner is there (x, y), or -1 to ask only.
         // The answer: how large the window wants to be there.
         {
           SIZE size = { 0, 0 } ;
           SendMessage (m_Handle, WM_GETDPISCALEDSIZE, wParam, (LPARAM) &size) ;
           if (lParam != -1)
           {
             RECT there = { (short) LOWORD (lParam), (short) HIWORD (lParam), 0, 0 } ;
             there.right = there.left + size.cx ;
             there.bottom = there.top + size.cy ;
             SendMessage (m_Handle, WM_DPICHANGED, MAKEWPARAM (wParam, wParam), (LPARAM) &there) ;
           }
           return (MAKELRESULT (size.cx, size.cy)) ;
         }

    case WM_GETMINMAXINFO :
         if (maximized || m_Window.Placing)
           break ;
         // (while the user sizes the window it stays as it was when that began: a limit that became smaller would push the
         // window away from an edge that is being pulled)
         if (!m_Window.SizeMove)
           m_Window.Largest = LargestSize (m_Handle) ;
         pInfo = (MINMAXINFO *) lParam ;
         pInfo->ptMaxTrackSize = m_Window.Largest ;
         break ;

    case WM_MOVE :
         if (m_Handle == NULL)
           break ;
         // on another monitor: HDR as that one has it, at once
         if (!Behind () && HdrWindowMoved (m_Handle))
         {
           FollowWatchInterval (m_Window, m_Handle) ;
           PovInvalidateRect (m_Handle, NULL, false) ;
         }
         if (!IsIconic (m_Handle) && !maximized && !m_Window.Placing)
         {
           GetWindowRect (m_Handle, &rect) ;
           if (IsRectEmpty (&m_Window.ZoomedTo) || rect.left != m_Window.ZoomedTo.left || rect.top != m_Window.ZoomedTo.top)
           {
             m_Window.Left = rect.left ;
             m_Window.Top = rect.top ;
             SetRectEmpty (&m_Window.ZoomedTo) ;
           }
         }
         return (0) ;

    case WM_SIZE :
         if (m_Handle == NULL)
           break ;
         // the HDR presenter's window covers the client area
         HdrWindowSized (m_Handle) ;
         if (IsRender () && (wParam == SIZE_MINIMIZED || wParam == SIZE_MAXIMIZED || wParam == SIZE_RESTORED))
           renderwin_flags = wParam == SIZE_MINIMIZED ? WS_MINIMIZE : wParam == SIZE_MAXIMIZED ? WS_MAXIMIZE : 0 ;
         if (wParam != SIZE_MAXIMIZED && wParam != SIZE_RESTORED)
           return (0) ;
         if (m_Window.Placing)
           return (0) ;
         if (wParam == SIZE_MAXIMIZED)
         {
           m_Window.Placing = true ;
           SetScrollRange (m_Handle, SB_HORZ, 0, 0, true) ;
           SetScrollRange (m_Handle, SB_VERT, 0, 0, true) ;
           m_Window.Placing = false ;
           SetClassLongPtr (m_Handle, GCLP_HCURSOR, (LONG_PTR) LoadCursor (NULL, m_Rendering ? IDC_ARROW : IDC_CROSS)) ;
         }
         else
         {
           CatchUpWithScale () ;
           SetBars (m_Handle) ;
           if (SizeChanged (m_Window, m_Handle))
           {
             // the user has given it this size: what it shows is the part to show at another zoom too
             GetClientRect (m_Handle, &rect) ;
             m_Window.Part = PartShown (GetWidth(), GetHeight(), m_Window.Zoom, m_Window.XOffset, m_Window.YOffset, rect.right, rect.bottom) ;
           }
         }
         PovInvalidateRect (m_Handle, NULL, false) ;
         UpdateWindow (m_Handle) ;
         Title () ;
         return (0) ;

    case WM_VSCROLL :
    case WM_HSCROLL :
         {
           const int  bar = message == WM_HSCROLL ? SB_HORZ : SB_VERT ;
           SCROLLINFO info = { sizeof (info), SIF_RANGE | SIF_TRACKPOS } ;
           int        to = bar == SB_HORZ ? m_Window.XOffset : m_Window.YOffset ;

           GetClientRect (m_Handle, &rect) ;
           const int  page = bar == SB_HORZ ? rect.right : rect.bottom ;
           // (the codes for left and right are those for up and down)
           switch (LOWORD (wParam))
           {
             case SB_LINEUP :
                  to-- ;
                  break ;

             case SB_LINEDOWN :
                  to++ ;
                  break ;

             case SB_PAGEUP :
                  to -= page ;
                  break ;

             case SB_PAGEDOWN :
                  to += page ;
                  break ;

             case SB_THUMBPOSITION :
             case SB_THUMBTRACK :
                  to = HIWORD (wParam) ;
                  // the message has no room for more than 16 bits, and a picture can be shown larger than that
                  if (GetScrollInfo (m_Handle, bar, &info) && info.nMax > 0xffff)
                    to = info.nTrackPos ;
                  break ;
           }
           ScrollTo (bar == SB_HORZ ? to : m_Window.XOffset, bar == SB_HORZ ? m_Window.YOffset : to) ;
         }
         return (0) ;

    case WM_PAINT :
         // in HDR, when the window's monitor is in HDR mode and the picture was kept as floats (pvhdr.cpp)
         if (!IsIconic (m_Handle) && PaintHdr ())
           return (0) ;
         hdc = BeginPaint (m_Handle, &ps) ;
         if (IsIconic (m_Handle))
         {
           EndPaint (m_Handle, &ps) ;
           return (0) ;
         }
         PaintPicture (hdc) ;
         if (m_RBand != 0 && m_BandShown)
         {
           // a selection is being dragged: its outline goes back over what was just painted (the same XOR drawing as
           // in WM_MOUSEMOVE, clipped to the painted area), so that the XOR that takes it away finds it there
           pts [0] = m_RB1 ;
           pts [1] = m_RB1 ;
           pts [1].x = m_RB2.x ;
           pts [2] = m_RB2 ;
           pts [3] = m_RB2 ;
           pts [3].x = m_RB1.x ;
           pts [4] = m_RB1 ;
           hpen = (HPEN) SelectObject (hdc, CreatePen (PS_DOT, 1, RGB (192, 192, 192))) ;
           oldMode = SetROP2 (hdc, R2_XORPEN) ;
           Polyline (hdc, pts, 5) ;
           SetROP2 (hdc, oldMode) ;
           DeleteObject (SelectObject (hdc, hpen)) ;
         }
         EndPaint (m_Handle, &ps) ;
         return (0) ;

    case WM_TIMER :
         if (wParam != HdrTimer)
           break ;
         // HDR switched on or off, another monitor, a new white level or peak: the picture is painted again. (The monitors are
         // looked at for the window in front only: what the presenter does follows from the last look.)
         if (!Behind () && WatchMonitors (m_Window, m_Handle))
           PovInvalidateRect (m_Handle, NULL, false) ;
         return (0) ;

    case WM_DESTROY :
         KillTimer (m_Handle, HdrTimer) ;
         // the HDR presenter goes with the window (its swap chain before its window)
         HdrWindowGone (m_Handle) ;
         // (another display's window can be the render window by now)
         if (IsRender () && (GetLastRender () == NULL || GetLastRender ()->GetHandle () == NULL || GetLastRender ()->GetHandle () == m_Handle))
           gWindows.RenderWindowGone () ;
         // what still comes for the window is not for this display any more
         SetWindowLongPtr (m_Handle, 0, 0) ;
         m_Handle = NULL ;
         return (0) ;
  }
  return (DefWindowProc (m_Handle, message, wParam, lParam)) ;
}

LRESULT CALLBACK WinLegacyDisplay::StaticWindowProc (HWND handle, UINT message, WPARAM wParam, LPARAM lParam)
{
#pragma warning(push)
#pragma warning(disable : 4312)
  WinLegacyDisplay *p = reinterpret_cast<WinLegacyDisplay *> (GetWindowLongPtr (handle, 0)) ;
#pragma warning(pop)

  // the render's thread may have given the window to the next frame's display just now (TakeOver ())
  if (p != NULL && p->m_GivenUp)
    p = reinterpret_cast<WinLegacyDisplay *> (GetWindowLongPtr (handle, 0)) ;
  if (p == NULL || p->m_Handle == NULL)
  {
    // this is possible during window creation (we haven't yet set the value), and for the last message of a window that goes
    return (DefWindowProc (handle, message, wParam, lParam)) ;
  }

  return p->WindowProc (message, wParam, lParam);
}

HPALETTE WinLegacyDisplay::CreatePalette (RGBQUAD *rgb, int entries, bool use8bpp)
{
  int         i ;
  HDC         hdc ;
  LogPal      Palette = { 0x300, 256 } ;

  if (use8bpp)
  {
    if (rgb)
    {
      Palette.entries = entries ;
      for (i = 0 ; i < entries ; i++, rgb++)
      {
        Palette.pe [i].peRed = rgb->rgbRed ;
        Palette.pe [i].peGreen = rgb->rgbGreen ;
        Palette.pe [i].peBlue = rgb->rgbBlue ;
        Palette.pe [i].peFlags = PC_NOCOLLAPSE ;
      }
    }
    else
    {
      // Copy the halftone palette into the DIB palette entries, and read the
      // current system palette entries to ensure we have an identity palette mapping.
      hdc = GetDC (NULL) ;
      memcpy (m_BitmapTemplate.colors, halftonePal, sizeof (halftonePal)) ;
      GetSystemPaletteEntries (hdc, 0, 256, Palette.pe) ;
      for (i = 0 ; i < 10 ; i++)
      {
        m_BitmapTemplate.colors [i].rgbRed = Palette.pe [i].peRed ;
        m_BitmapTemplate.colors [i].rgbGreen = Palette.pe [i].peGreen ;
        m_BitmapTemplate.colors [i].rgbBlue = Palette.pe [i].peBlue ;
        Palette.pe [i].peFlags = 0 ;
        m_BitmapTemplate.colors [i + 246].rgbRed = Palette.pe [i + 246].peRed ;
        m_BitmapTemplate.colors [i + 246].rgbGreen = Palette.pe [i + 246].peGreen ;
        m_BitmapTemplate.colors [i + 246].rgbBlue = Palette.pe [i + 246].peBlue ;
        Palette.pe [i + 246].peFlags = 0 ;
      }
      while (i < 246)
      {
        Palette.pe [i].peRed = m_BitmapTemplate.colors [i].rgbRed ;
        Palette.pe [i].peGreen = m_BitmapTemplate.colors [i].rgbGreen ;
        Palette.pe [i].peBlue = m_BitmapTemplate.colors [i].rgbBlue ;
        Palette.pe [i++].peFlags = PC_NOCOLLAPSE ;
      }
      ReleaseDC (NULL, hdc) ;
    }
    return (::CreatePalette ((LOGPALETTE *) &Palette)) ;
  }
  return (NULL) ;
}

}

////////////////////////////////////////////////////////////////////////////////////////
//
// The render window and the window of a picture file, on the screen and off it. Why one of them is not on the screen is kept in
// gWindows (pvrenderwin.h); here the windows are shown and hidden as it says. All this is for the UI thread.
//
////////////////////////////////////////////////////////////////////////////////////////

namespace povwin
{

using namespace pov_frontend ;

// how a window comes onto the screen
enum
{
  scKeyboard,                                       // in front of all others, and it has the keyboard
  scInFront,                                        // in front of all others, but the keyboard stays where it is
  scBack                                            // as Windows shows it again, but the keyboard stays where it is
} ;

void FollowMainWindow (HWND hWnd, bool final)
{
  WinDisplay            *render = GetLastRender () ;

  MainMoves = !final ;
  Follow (StateOf (hWnd), hWnd, final) ;
  // the window of the last render goes along while it waits behind an opened picture
  if (render != NULL && render->GetHandle () != hWnd)
    Follow (StateOf (render->GetHandle ()), render->GetHandle (), final) ;
}

void RenderWindowMenus (void)
{
  HWND                  hWnd = GetRenderwinHandle () ;
  const bool            there = IsWindow (hWnd) != 0 ;
  const bool            visible = there && IsWindowVisible (hWnd) ;

  PVEnableMenuItem (CM_RENDERSHOW, there && !visible ? MF_ENABLED : MF_GRAYED) ;
  PVEnableMenuItem (CM_RENDERCLOSE, visible ? MF_ENABLED : MF_GRAYED) ;
}

static void ShowOrHide (WinDisplay *Display, bool OnScreen, int How)
{
  HWND                  hWnd = Display != NULL ? Display->GetHandle () : NULL ;

  if (hWnd == NULL || OnScreen == (IsWindowVisible (hWnd) != 0))
    return ;
  if (!OnScreen)
    ShowWindow (hWnd, SW_HIDE) ;
  else if (How == scInFront)
    SetWindowPos (hWnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW) ;
  else
    ShowWindow (hWnd, How == scKeyboard ? SW_SHOW : SW_SHOWNA) ;
}

static void ClosePicture (bool KeepKeyboard) ;

// Both windows are shown or hidden as the rules say, one that comes as How says. (The picture file's first: when it is opened,
// it is there before the render window behind it goes.)
static void ApplyWindows (int How)
{
  ShowOrHide (dynamic_cast<WinDisplay *> (gWindows.Picture ()), gWindows.PictureOnScreen (), How) ;
  ShowOrHide (GetLastRender (), gWindows.RenderOnScreen (), How) ;
  RenderWindowMenus () ;
}

bool RenderWindowHasKeyboard (void)
{
  const HWND            hWnd = GetRenderwinHandle () ;

  return (hWnd != NULL && GetActiveWindow () == hWnd) ;
}

// Whoever types or clicks somewhere while a scene is read wants the keyboard to stay there. (A key that is still held from
// before the render does not count.)
void RenderWindowInput (const MSG& Message)
{
  switch (Message.message)
  {
    case WM_KEYDOWN :
    case WM_SYSKEYDOWN :
         if ((HIWORD (Message.lParam) & KF_REPEAT) == 0)
           gWindows.UserInput () ;
         break ;

    case WM_LBUTTONDOWN :
    case WM_RBUTTONDOWN :
    case WM_MBUTTONDOWN :
    case WM_NCLBUTTONDOWN :
    case WM_NCRBUTTONDOWN :
         gWindows.UserInput () ;
         break ;
  }
}

void RenderWindowStarts (bool HadKeyboard, bool RealTime)
{
  SaidWithoutWindow = false ;
  ClosePicture (HadKeyboard) ;
  gWindows.RenderStarts (HadKeyboard, RealTime) ;
  // The window of a real-time render goes when it is to stay hidden for this one. (When the active window is hidden, Windows may activate
  // one of another program, and only the user can take it back from there.)
  if (!gWindows.RenderOnScreen () && RenderWindowHasKeyboard ())
    SetActiveWindow (main_window) ;
  ApplyWindows (scBack) ;
}

void RenderWindowAsked (void)
{
  WinLegacyDisplay::LetDisplaysGo () ;
  if (GetLastRender () == NULL)
    return ;
  const bool            hides = UnderlayHidesRenderWindow () ;
  gWindows.RenderAsks (hides, hides && UnderlayPictureOnShow ()) ;
  ApplyWindows (gWindows.TakesKeyboard (MakeRenderwinActive) ? scKeyboard : scInFront) ;
}

void ShowRenderWindow (void)
{
  if (GetRenderWindow () == NULL)
    return ;
  gWindows.Show () ;
  ApplyWindows (scKeyboard) ;
}

void CloseRenderWindow (void)
{
  if (gWindows.Picture () != NULL)
  {
    ClosePictureFile () ;
    return ;
  }
  if (GetLastRender () == NULL)
    return ;
  if (RenderwinIsChild && GetForegroundWindow () == GetRenderwinHandle ())
    SetForegroundWindow (main_window) ;
  gWindows.Close () ;
  ApplyWindows (scBack) ;
}

void RenderWindowWithMain (bool Away)
{
  // Windows takes along what the main window owns, and the program the others if it is to (Hide When Main Minimized). Whether a
  // window that is not there yet will go along follows from the settings.
  if (Away && !RenderwinIsChild && !HideRenderWithMain && (GetRenderwinHandle () == NULL || GetWindow (GetRenderwinHandle (), GW_OWNER) == NULL))
    return ;
  if (Away == gWindows.Away ())
    return ;
  gWindows.MainWindowAway (Away) ;
  ApplyWindows (scBack) ;
}

static bool IsInFrontOfMain (HWND hWnd)
{
  for (HWND at = GetWindow (main_window, GW_HWNDPREV) ; at != NULL ; at = GetWindow (at, GW_HWNDPREV))
    if (at == hWnd)
      return (true) ;
  return (false) ;
}

// Windows keeps a window in front of the one that owns it. The windows that are there change with the setting, not only the next one that is
// made: a render of the same size takes over the window of the one before it. (They are hidden for the change, since a window that belongs to
// another has no button on the taskbar, and the taskbar only notices that when a window is shown.)
void RenderWindowsInFront (void)
{
  WinDisplay            *displays [] = { dynamic_cast<WinDisplay *> (gWindows.Picture ()), GetLastRender () } ;

  for (WinDisplay *display : displays)
  {
    const HWND          hWnd = display != NULL ? display->GetHandle () : NULL ;

    if (hWnd == NULL)
      continue ;
    const bool          visible = IsWindowVisible (hWnd) != 0 ;
    const bool          active = GetActiveWindow () == hWnd ;
    // (When the active window is hidden, Windows may activate one of another program, and only the user can take it back from there.)
    if (active)
      SetActiveWindow (main_window) ;
    if (visible)
      ShowWindow (hWnd, SW_HIDE) ;
    SetWindowLongPtr (hWnd, GWLP_HWNDPARENT, (LONG_PTR) (RenderwinIsChild ? main_window : NULL)) ;
    if (!visible)
      continue ;
    // (one that belongs to another would be a small bar above the taskbar while it is minimized)
    ShowWindow (hWnd, active ? SW_SHOW : IsIconic (hWnd) && RenderwinIsChild ? SW_SHOWNOACTIVATE : SW_SHOWNA) ;
    if (RenderwinIsChild && !IsInFrontOfMain (hWnd))
    {
      // directly in front of it, and not of what else is there: the setting may have been changed in the Preferences
      const HWND        before = GetWindow (main_window, GW_HWNDPREV) ;
      SetWindowPos (hWnd, before != NULL ? before : HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) ;
    }
  }
}

// The window of a picture file is there, with the picture in it: it comes in front, with the keyboard, whatever the settings say
// about the window of a render. One that was open before it goes.
void PictureFileOpened (const shared_ptr<Display>& Picture)
{
  const shared_ptr<Display> before = gWindows.OpenPicture (Picture) ;

  gWindows.Show () ;
  ApplyWindows (scKeyboard) ;
  UpdateWindow (GetRenderwinHandle ()) ;
}

// KeepKeyboard: the render window takes the keyboard over if it comes
static void ClosePicture (bool KeepKeyboard)
{
  const shared_ptr<Display> picture = gWindows.ClosePicture () ;        // (it goes when this function ends)

  if (picture == nullptr)
    return ;
  HWND                  closing = dynamic_cast<WinDisplay&> (*picture).GetHandle () ;
  HWND                  render = GetRenderwinHandle () ;
  const bool            comes = render != NULL && gWindows.RenderOnScreen () ;

  if (render != NULL)
  {
    // meanwhile HDR can have been switched on or off, and what could not be shown in HDR may have been the file's picture
    HdrRenderStarts () ;
    WatchMonitors (StateOf (render), render) ;
    InvalidateRect (render, NULL, false) ;
  }
  // behind the window that goes, so that nothing else is seen in between
  if (comes)
    SetWindowPos (render, closing, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW) ;
  if (closing != NULL && GetActiveWindow () == closing)
  {
    // The keyboard goes back to the main window; but not if that would come over the render window then, or is not there itself
    const bool over = !comes || (!KeepKeyboard && GetWindow (render, GW_OWNER) == main_window) ;
    const bool there = IsWindowVisible (main_window) && !IsIconic (main_window) ;
    if (over && there)
      SetActiveWindow (main_window) ;
    else if (comes)
      SetActiveWindow (render) ;
  }
  if (closing != NULL)
    ShowWindow (closing, SW_HIDE) ;
  RenderWindowMenus () ;
}

void ClosePictureFile (void)
{
  ClosePicture (false) ;
}

// The render window for the picture behind the text (pvunderlaygui.h): what is asked and said is about the render window, also
// while a picture file is open.
void UnderlayShowRenderWindow (void)
{
  if (GetLastRender () == NULL)
    return ;
  gWindows.Keep (false, true) ;
  ApplyWindows (scInFront) ;
}

void UnderlayHideRenderWindow (bool Chosen)
{
  gWindows.Keep (true, Chosen) ;
  ApplyWindows (scBack) ;
}

bool UnderlayRenderWindowVisible (void)
{
  return (gWindows.RenderShown ()) ;
}

bool UnderlayRenderWindowKept (void)
{
  return (gWindows.RenderKept ()) ;
}

// the render shown under the text of a pane (pvunderlaygui.h): the last render's picture
bool UnderlayCopyPicture (std::vector<unsigned char> *Bits, int *Width, int *Height, unsigned *Generation)
{
  return (pov_frontend::WinLegacyDisplay::CopyPicture (Bits, Width, Height, Generation)) ;
}

unsigned UnderlayPictureChanges (void)
{
  return (pov_frontend::WinLegacyDisplay::PictureChangeCount ()) ;
}

unsigned UnderlayPictureGeneration (void)
{
  return (pov_frontend::WinLegacyDisplay::PictureGenerationCount ()) ;
}

}
