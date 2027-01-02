//******************************************************************************
///
/// @file windows/pvdisplay.h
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

#ifndef __PVDISPLAY_H__
#define __PVDISPLAY_H__

#include <windows.h>

#include <atomic>
#include <string>
#include <vector>

#include "vfe.h"
#include "pvengine.h"
#include "pvhdr.h"
#include "pvrenderview.h"
#include "pvrenderwin.h"

// posted to the main window when a real-time render (+RTR) has finished a frame for the render window to show
#define RENDER_FRAME_MESSAGE (WM_USER + 1060)
// posted to the main window the first time the render window has shown a picture in HDR (pvhdr.cpp)
#define RENDER_HDR_MESSAGE (WM_USER + 1065)
// posted to the main window when a render asks for its window to be shown: the UI thread decides (RenderWindowAsked())
#define RENDER_SHOW_MESSAGE (WM_USER + 1070)

namespace povwin
{
  extern int  RenderwinPlacement ;                  // RenderPlacement (renderpos.h): [RenderWindow] Placement
  extern int  RenderwinSide ;                       // RenderSide: [RenderWindow] PlacementSide
  extern int  RenderwinGap ;                        // [RenderWindow] PlacementGap: pixels between the drawn frames
  extern int  RenderwinShift ;                      // [RenderWindow] PlacementShift: pixels below the main window's top
  extern int  RenderwinFollow ;                     // RenderFollow (renderpos.h): [RenderWindow] Follow
  extern bool RenderwinDragSelects ;                // [RenderWindow] DragSelects: a plain drag selects (as it once did)
  extern bool RenderwinPositionStored ;             // pvengine.ini held a position for the render window at start
  extern bool RenderwinPlacementAdvice ;            // the new default moved the window: say so once the render is over
  extern int  RenderwinHdr ;                        // [RenderWindow] HDRDisplay: HdrOff, HdrAutomatic (pvhdr.h)
  extern int  RenderwinHdrLimit ;                   // [RenderWindow] HDRHighlights: 2, 4 or 8 times white, 0 the display's maximum

  void RenderPlacementPending (void) ;              // a render starts: the window may go beside the main window
  bool TakeRenderPlacement (void) ;                 // whether to place it now (once per render)
  void PlaceRenderWindow (HWND RenderWindow) ;      // beside the main window, as the settings say (the UI thread)
  void SeenWhole (HWND Window, RECT *Place) ;       // the place for a WINDOWPLACEMENT changed so that all of the window is seen
  // the main window moved or changed size (Final: the move has ended, or it was not the user's drag): an attached render
  // window, or that of a picture file, keeps its place beside it
  void FollowMainWindow (HWND RenderWindow, bool Final) ;

  // The two windows that show a picture come and go by these calls: the render window, and that of a picture file, which is in
  // front of it while one is open (the rules are in pvrenderwin.h). All are for the UI thread; a render's own thread only asks
  // for its window (WinLegacyDisplay::Show()).
  bool RenderWindowHasKeyboard (void) ;             // the window in front
  void RenderWindowInput (const MSG& Message) ;     // every message of the main loop
  void RenderWindowStarts (bool HadKeyboard, bool RealTime) ;   // a render starts: a picture file that is open is closed
  void RenderWindowAsked (void) ;                   // RENDER_SHOW_MESSAGE
  void ShowRenderWindow (void) ;                    // CM_RENDERSHOW: the one in front, with the keyboard
  void CloseRenderWindow (void) ;                   // CM_RENDERCLOSE: the render window is hidden, a picture file is closed
  void PictureFileOpened (const std::shared_ptr<pov_frontend::Display>& Picture) ;
  void ClosePictureFile (void) ;                    // the render window comes back as it was, or stays away as it was
  void RenderWindowWithMain (bool Away) ;           // the main window is minimized or goes into the tray, or it is back
  void RenderWindowsInFront (void) ;                // CM_RENDERABOVEMAIN: whether both stay in front of the main window
  void RenderWindowMenus (void) ;                   // what the menus offer: to show the one in front, or to close it

  // What belongs to one window, the render window or that of a picture file, and not to the render or the file whose picture is
  // in it: where the window is, and how it shows the picture. Only the UI thread changes it, and has the whole window painted
  // then: what a render's thread makes of it in between does no harm.
  struct PictureWindow
  {
    PictureWindow (int& left, int& top) ;

    int&                Left ;                      // where it is, or the next one is to be (not where a zoom has put it)
    int&                Top ;
    // Placed beside the main window, it is attached to it: it keeps its side (and gap and shift) when the main window moves,
    // until the user moves it (the next placement attaches it again)
    bool                Attached ;
    bool                AttachedRight ;

    // how it shows its picture when it is not maximized: with this zoom, and scrolled by these offsets
    double              Zoom ;
    int                 XOffset ;
    int                 YOffset ;
    RenderPart          Part ;                      // what the window is there to show (pvrenderview.h)
    bool                Across ;                    // it has a scroll bar along the bottom
    bool                Down ;                      // ... down the right side
    ZoomPath            Zooms ;
    RECT                ZoomedTo ;                  // where a zoom has put it: not the place that the next window is to have

    SIZE                Size ;                      // its size when the program last looked: any other is the user's doing
    int                 Dpi ;                       // the scale that this size and its frame are for, that of its monitor
    POINT               Largest ;                   // how large the user can make it
    bool                Placing ;                   // the program changes its size or its bars, and paints it when that is done
    bool                SizeMove ;                  // the user is moving or sizing it
    bool                Moved ;
    bool                Sized ;
    // A plain drag in the window moves it (with Drag Selects an Area, Shift with a drag does): the button went down here and
    // the mouse has not gone far enough yet to make it a drag
    bool                DragPending ;
    POINT               DragFrom ;
    int                 WheelTurns ;                // turns of the wheel that are not a step of the zoom yet
    int                 WheelPixels ;               // ... that are not a pixel to scroll by yet

    std::string         Caption ;                   // a render's title, without what it says of the zoom
    UINT                HdrInterval ;               // how often its timer has it look at the monitors (WatchMonitors())
  } ;
}

namespace pov_frontend
{
  using namespace vfe;
  using namespace povwin;

  // The display of the last render, or of the one that is running. Its window is the render window.
  extern shared_ptr<Display> gDisplay;
  // the picture file that is open, and which of the two windows is on the screen: the UI thread
  extern RenderWindows<Display> gWindows;

  class WinDisplay : public vfeDisplay
  {
    public:
      WinDisplay(unsigned int w, unsigned int h, vfeSession *session, bool visible) :
          vfeDisplay(w, h, session, visible), m_Handle (NULL) {};
      virtual ~WinDisplay() {} ;
      virtual bool CreateRenderWindow (void) = 0;
      virtual void Close() = 0;
      virtual void Show() = 0;
      virtual bool TakeOver(WinDisplay *display) = 0;
      virtual bool IsVisible() { return (m_Handle != NULL) && (IsWindowVisible (m_Handle)) ; }
      virtual HWND GetHandle() { return m_Handle; }
      virtual void SetCaption(LPCTSTR Caption) { if (m_Handle != NULL) SetWindowText (m_Handle, Caption); }
      virtual void SetRenderState(bool IsRendering) = 0 ;
      // false for a picture file (pvpicturewin.cpp)
      virtual bool IsRender() const { return true; }

    protected:
      virtual LRESULT WindowProc (UINT message, WPARAM wParam, LPARAM lParam) = 0;
      HWND m_Handle;
      HWND m_AuxHandle;
  };

  class WinLegacyDisplay : public WinDisplay
  {
    public:
      // Own: what belongs to its window, or NULL for the render window, which stays from one render to the next
      WinLegacyDisplay(unsigned int w, unsigned int h, vfeSession *session, bool visible, PictureWindow *Own = NULL);
      virtual ~WinLegacyDisplay();

      void Initialise();
      void Close();
      void Show();
      bool TakeOver(WinDisplay *display);
      void DrawPixel(unsigned int x, unsigned int y, const RGBA8& colour);
      void DrawRectangleFrame(unsigned int x1, unsigned int y1, unsigned int x2, unsigned int y2, const RGBA8& colour);
      void DrawFilledRectangle(unsigned int x1, unsigned int y1, unsigned int x2, unsigned int y2, const RGBA8& colour);
      void DrawPixelBlock(unsigned int x1, unsigned int y1, unsigned int x2, unsigned int y2, const RGBA8 *colour);
      void Clear();
      void SharedBufferUnmapping();                 // vfe's worker thread: the shared display buffer (+SM) is going
      void SetCaption (LPCTSTR Caption);
      void SetRenderState(bool IsRendering);
      // the next drag marks a part of the picture to render, whatever a drag does otherwise (Select Area to Render)
      void SelectArea(bool On);
      bool SelectsArea() const { return m_SelectArea; }
      bool CreateRenderWindow (void);
      PictureWindow& GetWindow(void) { return m_Window; }
      // the zoom commands of the render window (CM_PICTUREZOOMIN and the three after it)
      virtual void Command (int id);
      static LRESULT CALLBACK StaticWindowProc (HWND handle, UINT message, WPARAM wParam, LPARAM lParam);
      static HPALETTE CreatePalette (RGBQUAD *rgb, int entries, bool use8bpp);
      BITMAPINFOHEADER& GetBMIH(void) { return m_Bitmap.header; }
      unsigned char *GetBitmapSurface() { return m_BitmapSurface; }

      // Real-time raytracing (+RTR): the frames are taken from a mailbox, the newest when the window is ready for one,
      // instead of each being drawn by DrawPixelBlock() (see pvdisplay.cpp)
      bool WantsFrameMailbox();
      void AttachFrameMailbox(const shared_ptr<pov_base::FrameMailbox>& mailbox);
      static void FrameMessage (void) ;             // the UI thread: RENDER_FRAME_MESSAGE, or the frame timer
      static void LetDisplaysGo (void) ;            // the UI thread: the displays that others have taken the place of
      static void FramesEnd (bool Detach) ;         // any thread: the render no longer runs (Detach: no more messages)
      static void FrameStatus (char *Text, size_t Size) ;   // the UI thread: the rate shown added to the status text
      static void DisplayChanged (void) ;           // the UI thread: WM_DISPLAYCHANGE, WM_SETTINGCHANGE (HDR)

      // The render shown under the text of a pane (pvunderlaygui.cpp): the UI thread copies the picture of the render
      // window (gDisplay) under the frame lock, as 24 bits a pixel (blue, green, red; rows from the bottom; each row
      // padded to four bytes; the 8-bit palette display's indices looked up in its palette); false when there is none.
      // The count changes whenever the picture of a render may have changed.
      // A bitmap that holds no pixels a render drew (cleared, and nothing drawn since) is no picture: false. Generation
      // receives the picture's generation read under the same lock. With Bits NULL nothing is copied: the answer, the
      // size and the generation only.
      static bool CopyPicture (std::vector<unsigned char> *Bits, int *Width, int *Height, unsigned *Generation) ;
      static unsigned PictureChangeCount (void) ;
      // the picture's generation: moves when the render window comes to hold pixels a render's display drew
      static unsigned PictureGenerationCount (void) ;

      // HDR (pvhdr.cpp): the pixels as floats, kept while a monitor is in HDR mode, which the presenter shows when the
      // window's monitor is in HDR mode
      bool WantsFloatPixels();
      void DrawPixelFloat(unsigned int x, unsigned int y, const RGBAFloat& colour);
      void DrawFilledRectangleFloat(unsigned int x1, unsigned int y1, unsigned int x2, unsigned int y2, const RGBAFloat& colour);
      void DrawPixelBlockFloat(unsigned int x1, unsigned int y1, unsigned int x2, unsigned int y2, const RGBAFloat *colour);

    protected:
      LRESULT WindowProc (UINT message, WPARAM wParam, LPARAM lParam);
      // The zoom (see SetZoom() in pvdisplay.cpp). The size shown is the picture's at the zoom of a window that is not
      // maximized, which the window is scrolled over.
      int ShownWidth (void) ;
      int ShownHeight (void) ;
      virtual double OpeningZoom (void) { return (1.0) ; }          // of a window that is made for this display
      double ScreenZoom (void) ;                    // that shows the whole picture
      double ZoomNow (void) ;                       // also of a maximized window
      void SetZoom (double Zoom, const POINT *At) ;
      void ShowWhole (void) ;
      bool CanZoom (int id) ;                       // the command would change something
      void ScrollTo (int x, int y) ;
      bool Dragging (void) ;                        // a zoom would move the window away under the mouse
      bool ViewKey (unsigned Key) ;
      void Wheel (int Turns, unsigned Keys, POINT At) ;
      virtual void ContextMenu (POINT pt) ;
      virtual void Title (void) ;                   // again, when the zoom has changed or the window has another state
      // a row of the bitmap, as blue, green, red (y from the top)
      void PutRow (unsigned y, const unsigned char *bgr) ;
      bool DragWouldSelect (bool shift);
      void InvalidatePixelBlock(unsigned int x1, unsigned int y1, unsigned int x2, unsigned int y2);
      inline void SetPixel (unsigned int x, unsigned int y, uchar colour);
      inline void SetPixel (unsigned int x, unsigned int y, const RGBA8 *colour);
      // what the UI thread does with a frame taken once it has left the frame lock
      struct FrameTaken
      {
        HWND Paint ;                                // the window to paint now, or NULL
        shared_ptr<std::vector<RGBA8> > Pixels ;    // for the GUI extensions, or none
        unsigned Width ;
        unsigned Height ;
      } ;
      static void FramePublished (void *Context) ;
      bool TakeNewFrame (FrameTaken *Taken) ;
      void WaitForDue (LONGLONG Ticks) ;
      void FrameCounters (void) ;
      void DetachFrameMailbox (void) ;
      void EndFrames (void) ;
      void ClearFloats (void) ;
      RenderView View (void) ;                      // where the picture is in the window (any thread)
      void PaintPicture (HDC hdc) ;
      bool PaintHdr (void) ;
      void PlaceWindow (HWND hWnd, const RenderPlace& Place, int Dpi) ;
      void SetBars (HWND hWnd) ;
      POINT LargestSize (HWND hWnd) ;
      void OpeningPlace (int Dpi, bool Beside, int *Width, int *Height) ;
      void RendersWithoutWindow (const char *Why) ;
      RenderPlace PlaceAtScale (int Dpi) ;
      void TakeScale (int Dpi, int Left, int Top) ;
      void CatchUpWithScale (void) ;
      bool OpensBeside (void) ;
      void PictureChanged (void) ;
      // whether the window of a picture file is in front of this one, which waits behind it
      bool Behind (void) const { return (IsRender () && gWindows.Picture () != NULL) ; }
      // where a row of the picture begins in the bitmap
      unsigned char *BitmapRow (unsigned y) { return (m_BitmapSurface + (size_t) BitmapRowStart (GetHeight (), y, m_BytesPerLine)) ; }
      PictureWindow& m_Window ;
      unsigned char *m_BitmapSurface ;
      BitmapInfo m_Bitmap ;
      static BitmapInfo m_BitmapTemplate ;
      int m_LastY;
      int m_BytesPerLine;
      HBITMAP m_ErrorBitmap ;
      int m_RBand;
      POINT m_RB1;
      POINT m_RB2;
      int m_LastMouseX;
      int m_LastMouseY;
      bool m_Depth8Bit;
      bool m_RealTime;                              // the display of a real-time render (+RTR)
      bool m_Rendering;
      bool m_Initialised;
      // The next display has the window now (TakeOver()). m_Handle stays, for what this one's window procedure is still doing.
      std::atomic<bool> m_GivenUp;

      // the frames of a real-time render (see AttachFrameMailbox() in pvdisplay.cpp); all but m_FrameSignalled are
      // used under the frame lock there
      shared_ptr<pov_base::FrameMailbox> m_Mailbox;
      shared_ptr<std::vector<RGBA8> > m_Frame;     // the frame taken, as the 8-bit pixels the window shows
      volatile LONG m_FrameSignalled;               // a frame message is on its way, or the UI thread will look again
      bool m_FramesEnded;                           // the render no longer runs: the picture stays as it is
      bool m_SharedBufferGoing;                     // vfe has said that it unmaps the shared display buffer (+SM)
      unsigned m_LastSerial;                        // the number of the last frame taken
      unsigned m_FramesShown;
      unsigned m_FramesDropped;                     // finished but never taken (the gaps between the numbers)
      unsigned m_FramesDisorder;                    // taken with a number not above the one before (never expected)
      unsigned m_ConvertMicroseconds;               // how long the last frame took to put into the picture
      unsigned m_EncodeMicroseconds;                // ... of which EncodeRGBA8() took this long
      LONGLONG m_NextFrameDue;                      // performance counter: no frame is shown before this
      LONGLONG m_FrameInterval;                     // the monitor's refresh interval, in performance counter ticks
      HMONITOR m_FrameMonitor;                      // the monitor m_FrameInterval belongs to

      // the picture as floats for HDR, or none (see ClearFloats() in pvdisplay.cpp); set under the picture lock there
      std::shared_ptr<HdrPicture> m_Floats;
      bool m_BandShown;                             // the selection being dragged is on screen (HDR: the presenter draws it)
      bool m_SelectArea;                            // SelectArea(): until an area has been marked

      // For the render shown under the text of a pane (pvunderlaygui.cpp). m_Drawn: the bitmap holds pixels a render
      // drew; false for a new bitmap and after Clear(), true from the first pixel, block, rectangle or real-time frame
      // drawn, carried over by TakeOver(). m_Counted: the picture's generation has moved for this display (it moves
      // once, when the display is the render window's and m_Drawn is true). Both are set under the frame lock, where
      // CopyPicture() reads them.
      bool m_Drawn;
      bool m_Counted;
      void DrawnLocked(void);                       // the first pixels drawn (the frame lock held)
      void Drawn(void);                             // the same, taking the frame lock when they are the first
      void BecomeRenderWindow(void);                // gDisplay becomes this display's (Show(), DrawPixelBlock())
  };

  // the last render's display (gDisplay)
  inline WinDisplay *GetLastRender (void)
  {
    return dynamic_cast<WinDisplay *>(gDisplay.get()) ;
  }

  // the display whose window is in front: the picture file's while one is open, else the last render's (the UI thread)
  inline WinDisplay *GetRenderWindow (void)
  {
    return dynamic_cast<WinDisplay *>(gWindows.Front (gDisplay)) ;
  }

  inline HWND GetRenderwinHandle (void)
  {
    WinDisplay *wd = GetRenderWindow () ;
    return wd != NULL ? wd->GetHandle() : NULL ;
  }
}

#endif
