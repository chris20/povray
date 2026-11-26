//******************************************************************************
///
/// @file windows/cmedit/msgpane.cpp
///
/// The message pane: a read-only Scintilla view of the host's messages. The
/// host keeps the container window (the old message window) and hands the
/// lines over through the functions in msgpane.h; this module owns the
/// Scintilla window inside the container, converts the text to UTF-8, styles
/// each line by its kind and appends in batches.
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

#include <windows.h>
#include <commctrl.h>
#include <string.h>

#include <string>
#include <vector>

#include "Scintilla.h"
#include "msgpane.h"
#include "..\pvdpi.h"

// the editor's small-pane state (editorinterface.cpp): Esc in the pane closes the small pane as Esc in an editor does
extern bool             MessagePaneVisible ;
void                    ShowMessagePane (void) ;
extern "C" void         SetTabFocus (void) ;

namespace
{

const int               MarkerDivider = 0 ;         // markers 25-31 are kept free for folding
const int               LeftMargin = 4 ;            // pixels at 96 DPI
const size_t            MaxLines = 500000 ;         // safety cap; the oldest tenth goes when it is exceeded
const DWORD             FlushInterval = 50 ;        // milliseconds between writes to Scintilla

struct QueuedLine
{
  MessagePaneKind       Kind ;
  size_t                Length ;                    // bytes in the queue, the separator before the line included
} ;

HWND                    Container ;
HWND                    Sci ;
WNDPROC                 OldSciProc ;
SciFnDirect             Fn ;
sptr_t                  Ptr ;
int                     Dpi = 96 ;

// complete lines not yet written to Scintilla: UTF-8, each preceded by "\r\n" unless it is the first line of all
std::string             Queue ;
std::vector<QueuedLine> QueueLines ;
size_t                  Lines ;                     // complete lines, written and queued
MessagePaneKind         LastKind = mpkNormal ;      // of the last complete line (consecutive dividers collapse)

// the open line: the unfinished last line, shown after the complete lines
bool                    OpenActive ;
bool                    OpenShown ;                 // it is in the document now
bool                    OpenChanged ;               // the document does not show its current state
MessagePaneKind         OpenKind = mpkNormal ;
std::string             OpenText ;

int                     BatchDepth ;
DWORD                   LastFlush ;
UINT_PTR                FlushTimer ;
bool                    Following = true ;          // the view keeps the end in sight until the user scrolls away
bool                    InUserInput ;               // the Scintilla window is handling the user's input
std::wstring            Wide ;                      // conversion buffer

sptr_t Call (unsigned int message, uptr_t wParam = 0, sptr_t lParam = 0)
{
  return (Fn (Ptr, message, wParam, lParam)) ;
}

COLORREF Blend (COLORREF a, COLORREF b, int Percent)
{
  return (RGB (GetRValue (a) + (GetRValue (b) - GetRValue (a)) * Percent / 100,
               GetGValue (a) + (GetGValue (b) - GetGValue (a)) * Percent / 100,
               GetBValue (a) + (GetBValue (b) - GetBValue (a)) * Percent / 100)) ;
}

bool IsDark (COLORREF c)
{
  return ((GetRValue (c) * 299 + GetGValue (c) * 587 + GetBValue (c) * 114) / 1000 < 128) ;
}

sptr_t Opaque (COLORREF c)
{
  return ((sptr_t) (c & 0xffffff) | ((sptr_t) 0xff << 24)) ;
}

// the host's text is in the system ANSI code page; bytes that do not convert become the code page's default
// character rather than stopping the append. Line ends inside a line would split it, so they become blanks.
void AppendUtf8 (std::string &out, const char *s, size_t n)
{
  size_t i ;

  for (i = 0 ; i < n ; i++)
    if ((unsigned char) s [i] >= 0x80)
      break ;
  if (i == n)
  {
    size_t start = out.size () ;
    out.append (s, n) ;
    for (i = start ; i < out.size () ; i++)
      if (out [i] == '\r' || out [i] == '\n')
        out [i] = ' ' ;
    return ;
  }
  int wn = MultiByteToWideChar (CP_ACP, 0, s, (int) n, NULL, 0) ;
  if (wn > 0)
  {
    Wide.resize (wn) ;
    MultiByteToWideChar (CP_ACP, 0, s, (int) n, &Wide [0], wn) ;
    for (i = 0 ; i < Wide.size () ; i++)
      if (Wide [i] == L'\r' || Wide [i] == L'\n')
        Wide [i] = L' ' ;
    int un = WideCharToMultiByte (CP_UTF8, 0, Wide.data (), wn, NULL, 0, NULL, NULL) ;
    if (un > 0)
    {
      size_t start = out.size () ;
      out.resize (start + un) ;
      WideCharToMultiByte (CP_UTF8, 0, Wide.data (), wn, &out [start], un, NULL, NULL) ;
      return ;
    }
  }
  // the conversion failed as a whole: keep the ASCII and mark the rest
  for (i = 0 ; i < n ; i++)
    out += (unsigned char) s [i] < 0x80 && s [i] != '\r' && s [i] != '\n' ? s [i] : '?' ;
}

bool SmallPaneShown (void)
{
  HWND tabs = Container != NULL ? GetParent (Container) : NULL ;

  return (tabs != NULL && MessagePaneVisible && TabCtrl_GetCurSel (tabs) > 0) ;
}

// the last line is in view (or there is no view to speak of)
bool EndInView (void)
{
  if (Sci == NULL)
    return (true) ;
  sptr_t onScreen = Call (SCI_LINESONSCREEN) ;
  if (onScreen <= 0)
    return (true) ;
  sptr_t last = Call (SCI_GETLINECOUNT) - 1 ;
  sptr_t end = Call (SCI_VISIBLEFROMDOCLINE, last) + Call (SCI_WRAPCOUNT, last) ;
  return (Call (SCI_GETFIRSTVISIBLELINE) + onScreen >= end) ;
}

// scroll so that the last line is at the bottom; the selection and the caret stay where they are. Returns whether it
// had to scroll.
bool ShowEnd (void)
{
  sptr_t last = Call (SCI_GETLINECOUNT) - 1 ;
  sptr_t top = Call (SCI_VISIBLEFROMDOCLINE, last) + Call (SCI_WRAPCOUNT, last) - Call (SCI_LINESONSCREEN) ;
  if (top < 0)
    top = 0 ;
  if (Call (SCI_GETFIRSTVISIBLELINE) == top)
    return (false) ;
  Call (SCI_SETFIRSTVISIBLELINE, top) ;
  return (true) ;
}

void KillFlushTimer (void)
{
  if (FlushTimer != 0)
    KillTimer (NULL, FlushTimer) ;
  FlushTimer = 0 ;
}

// Text added at the start of a line goes in front of that line: Scintilla then moves the line's markers (and any
// other per-line data) down to the last line inserted. Appending after an empty last line (a divider) is such a case,
// so that line's markers are put back where they belong.
void AppendAtEnd (const char *text, size_t length)
{
  sptr_t last = Call (SCI_GETLINECOUNT) - 1 ;
  int    marks = Call (SCI_LINELENGTH, last) == 0 ? (int) Call (SCI_MARKERGET, last) : 0 ;

  Call (SCI_APPENDTEXT, length, (sptr_t) text) ;
  sptr_t now = Call (SCI_GETLINECOUNT) - 1 ;
  int    moved = marks & ~(int) Call (SCI_MARKERGET, last) ;
  if (moved == 0 || now == last)
    return ;
  for (int m = 0 ; m < 32 ; m++)
  {
    if ((moved & (1 << m)) != 0)
    {
      Call (SCI_MARKERDELETE, now, m) ;
      Call (SCI_MARKERADD, last, m) ;
    }
  }
}

// the open line is the document's last line, after the complete lines written so far (Lines counts the queued ones too)
void RemoveOpenLine (void)
{
  size_t written = Lines - QueueLines.size () ;
  sptr_t start = written > 0 ? Call (SCI_GETLINEENDPOSITION, written - 1) : 0 ;

  // a deleted line's markers would move to the line before it
  Call (SCI_MARKERDELETE, written, -1) ;
  Call (SCI_DELETERANGE, start, Call (SCI_GETLENGTH) - start) ;
  OpenShown = false ;
}

void AppendOpenLine (void)
{
  std::string text = Lines > 0 ? "\r\n" : "" ;
  text += OpenText ;
  sptr_t start = Call (SCI_GETLENGTH) ;
  AppendAtEnd (text.data (), text.size ()) ;
  Call (SCI_STARTSTYLING, start) ;
  Call (SCI_SETSTYLING, text.size (), OpenKind) ;
  if (OpenKind == mpkDivider)
    Call (SCI_MARKERADD, Lines, MarkerDivider) ;
  OpenShown = true ;
}

void Trim (void)
{
  if (Lines <= MaxLines)
    return ;
  size_t remove = MaxLines / 10 ;
  if (Lines - MaxLines > remove)
    remove = Lines - MaxLines ;
  bool divider = (Call (SCI_MARKERGET, remove) & (1 << MarkerDivider)) != 0 ;
  Call (SCI_DELETERANGE, 0, Call (SCI_POSITIONFROMLINE, remove)) ;
  // the markers of the removed lines have moved to what is now the first line
  if (!divider)
    Call (SCI_MARKERDELETE, 0, MarkerDivider) ;
  Lines -= remove ;
}

void FlushNow (void)
{
  KillFlushTimer () ;
  if (Sci == NULL || (Queue.empty () && !OpenChanged))
    return ;

  bool atEnd = Following || EndInView () ;
  Call (SCI_SETREADONLY, 0) ;
  if (OpenShown)
    RemoveOpenLine () ;
  if (!Queue.empty ())
  {
    sptr_t start = Call (SCI_GETLENGTH) ;
    size_t line = Lines - QueueLines.size () ;
    AppendAtEnd (Queue.data (), Queue.size ()) ;
    Call (SCI_STARTSTYLING, start) ;
    for (size_t i = 0 ; i < QueueLines.size () ; i++, line++)
    {
      Call (SCI_SETSTYLING, QueueLines [i].Length, QueueLines [i].Kind) ;
      if (QueueLines [i].Kind == mpkDivider)
        Call (SCI_MARKERADD, line, MarkerDivider) ;
    }
    Queue.clear () ;
    QueueLines.clear () ;
  }
  if (OpenActive)
    AppendOpenLine () ;
  OpenChanged = false ;
  Trim () ;
  Call (SCI_SETREADONLY, 1) ;
  LastFlush = GetTickCount () ;
  if (atEnd)
  {
    Following = true ;
    ShowEnd () ;
  }
}

VOID CALLBACK FlushTimerProc (HWND, UINT, UINT_PTR, DWORD)
{
  FlushNow () ;
}

// write now if the last write was long enough ago, else once the interval is up. WM_TIMER comes only when the message
// queue is otherwise empty, so a pending timer does not stop a write that is due (FlushNow cancels the timer).
void Schedule (void)
{
  if (BatchDepth > 0 || Sci == NULL)
    return ;
  DWORD since = GetTickCount () - LastFlush ;
  if (since >= FlushInterval)
    FlushNow () ;
  else if (FlushTimer == 0)
    FlushTimer = SetTimer (NULL, 0, FlushInterval - since, FlushTimerProc) ;
}

// a message by which the user can scroll the view: the scroll bar (also key2scroll), the wheel, keys, and the mouse
// while Scintilla has it captured (dragging a selection past the edge scrolls on mouse moves and on its timer)
bool IsUserScroll (HWND hWnd, UINT message)
{
  switch (message)
  {
    case WM_VSCROLL :
    case WM_MOUSEWHEEL :
    case WM_KEYDOWN :
    case WM_LBUTTONDOWN :
         return (true) ;

    case WM_MOUSEMOVE :
    case WM_TIMER :
         return (GetCapture () == hWnd) ;
  }
  return (false) ;
}

LRESULT CALLBACK SciWndProc (HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
  switch (message)
  {
    case WM_KEYDOWN :
    case WM_LBUTTONDOWN :
    case WM_RBUTTONDOWN :
         // keyboard selection, Ctrl+C and the mouse act on all of the text
         if (!Queue.empty () || OpenChanged)
           FlushNow () ;
         break ;

    case WM_CHAR :
         if (wParam == 0x1b && SmallPaneShown ())
         {
           MessagePaneVisible = false ;
           ShowMessagePane () ;
           SetTabFocus () ;
           return (0) ;
         }
         break ;
  }
  if (!IsUserScroll (hWnd, message) || hWnd != Sci)
    return (CallWindowProcW (OldSciProc, hWnd, message, wParam, lParam)) ;

  // Scintilla reports a scroll (SCN_UPDATEUI) only when it next paints, whoever caused it, so the user's scrolling is
  // recognised here instead: the pane's own scrolling goes through the direct function and never passes this way.
  // Leaving the end stops the following and coming back to it resumes it; a zoom changes neither.
  sptr_t top = Call (SCI_GETFIRSTVISIBLELINE) ;
  sptr_t zoom = Call (SCI_GETZOOM) ;
  InUserInput = true ;
  LRESULT result = CallWindowProcW (OldSciProc, hWnd, message, wParam, lParam) ;
  InUserInput = false ;
  if (Sci != NULL && Call (SCI_GETZOOM) == zoom && Call (SCI_GETFIRSTVISIBLELINE) != top)
    Following = EndInView () ;
  return (result) ;
}

}

//------------------------------------------------------------------------------------------------------------------------

bool MessagePaneCreate (HWND container)
{
  RECT        rect ;

  if (Sci != NULL)
    return (true) ;
  GetClientRect (container, &rect) ;
  Sci = CreateWindowEx (0,
                        "Scintilla",
                        "",
                        WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
                        0,
                        0,
                        rect.right,
                        rect.bottom,
                        container,
                        NULL,
                        (HINSTANCE) GetWindowLongPtr (container, GWLP_HINSTANCE),
                        NULL) ;
  if (Sci == NULL)
    return (false) ;
  Container = container ;
  Fn = (SciFnDirect) SendMessage (Sci, SCI_GETDIRECTFUNCTION, 0, 0) ;
  Ptr = (sptr_t) SendMessage (Sci, SCI_GETDIRECTPOINTER, 0, 0) ;

  Call (SCI_SETILEXER, 0, 0) ;                      // the pane styles as it appends
  Call (SCI_SETCODEPAGE, SC_CP_UTF8) ;
  Call (SCI_SETMODEVENTMASK, 0) ;
  Call (SCI_SETCOMMANDEVENTS, 0) ;
  Call (SCI_USEPOPUP, SC_POPUP_NEVER) ;             // the container shows the host's menu (WM_CONTEXTMENU)
  Call (SCI_SETUNDOCOLLECTION, 0) ;
  Call (SCI_EMPTYUNDOBUFFER) ;
  Call (SCI_SETEOLMODE, SC_EOL_CRLF) ;              // copied text gets Windows line ends
  Call (SCI_SETWRAPMODE, SC_WRAP_WORD) ;
  Call (SCI_SETHSCROLLBAR, 0) ;
  for (int m = 0 ; m <= SC_MAX_MARGIN ; m++)
    Call (SCI_SETMARGINWIDTHN, m, 0) ;
  // an underline marker is drawn in the text only if some margin's mask names it, even one of no width
  Call (SCI_SETMARGINTYPEN, 1, SC_MARGIN_SYMBOL) ;
  Call (SCI_SETMARGINMASKN, 1, 1 << MarkerDivider) ;
  Call (SCI_MARKERDEFINE, MarkerDivider, SC_MARK_UNDERLINE) ;
  Dpi = DpiForWindowOrSystem (Sci) ;
  Call (SCI_SETMARGINLEFT, 0, ScaleForDpi (LeftMargin, Dpi)) ;
  Call (SCI_SETREADONLY, 1) ;
  OldSciProc = (WNDPROC) SetWindowLongPtrW (Sci, GWLP_WNDPROC, (LONG_PTR) SciWndProc) ;

  // anything said before the window existed
  OpenChanged = OpenActive ;
  FlushNow () ;
  return (true) ;
}

void MessagePaneDestroyed (void)
{
  KillFlushTimer () ;
  Sci = NULL ;
  Container = NULL ;
  Fn = NULL ;
  Ptr = 0 ;
  OpenShown = false ;
}

HWND MessagePaneWindow (void)
{
  return (Sci) ;
}

void MessagePaneSetStyle (const MessagePaneStyle *style)
{
  if (Sci == NULL || style == NULL)
    return ;

  COLORREF    back = style->Background ;
  COLORREF    text = style->Colours [mpkNormal] ;
  std::string font ;

  // Scintilla reads the font name in the document's code page, which is UTF-8
  if (style->FontName != NULL)
    AppendUtf8 (font, style->FontName, strlen (style->FontName)) ;
  Call (SCI_STYLESETFONT, STYLE_DEFAULT, (sptr_t) font.c_str ()) ;
  Call (SCI_STYLESETSIZEFRACTIONAL, STYLE_DEFAULT, style->FontSize * SC_FONT_SIZE_MULTIPLIER) ;
  Call (SCI_STYLESETWEIGHT, STYLE_DEFAULT, style->FontWeight) ;
  Call (SCI_STYLESETFORE, STYLE_DEFAULT, text) ;
  Call (SCI_STYLESETBACK, STYLE_DEFAULT, back) ;
  Call (SCI_STYLECLEARALL) ;
  for (int k = 0 ; k < mpkCount ; k++)
    Call (SCI_STYLESETFORE, k, style->Colours [k]) ;
  Call (SCI_MARKERSETBACK, MarkerDivider, Blend (back, style->Colours [mpkDivider], 45)) ;
  Call (SCI_SETELEMENTCOLOUR, SC_ELEMENT_CARET, Opaque (text)) ;
  // Scintilla's light-grey selection does not suit a dark background: derive one from the two colours
  if (IsDark (back))
  {
    Call (SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_BACK, Opaque (Blend (back, text, 35))) ;
    Call (SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_ADDITIONAL_BACK, Opaque (Blend (back, text, 28))) ;
    Call (SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_SECONDARY_BACK, Opaque (Blend (back, text, 28))) ;
    Call (SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_INACTIVE_BACK, Opaque (Blend (back, text, 22))) ;
  }
  else
  {
    Call (SCI_RESETELEMENTCOLOUR, SC_ELEMENT_SELECTION_BACK) ;
    Call (SCI_RESETELEMENTCOLOUR, SC_ELEMENT_SELECTION_ADDITIONAL_BACK) ;
    Call (SCI_RESETELEMENTCOLOUR, SC_ELEMENT_SELECTION_SECONDARY_BACK) ;
    Call (SCI_RESETELEMENTCOLOUR, SC_ELEMENT_SELECTION_INACTIVE_BACK) ;
  }
}

void MessagePaneDpiChanged (int dpi)
{
  if (Sci == NULL || dpi <= 0)
    return ;
  Dpi = dpi ;
  Call (SCI_SETMARGINLEFT, 0, ScaleForDpi (LeftMargin, Dpi)) ;
}

void MessagePaneForward (UINT message, WPARAM wParam, LPARAM lParam)
{
  if (Sci != NULL)
    SendMessage (Sci, message, wParam, lParam) ;
}

void MessagePaneResize (int width, int height)
{
  if (Sci == NULL)
    return ;
  bool atEnd = Following || EndInView () ;
  MoveWindow (Sci, 0, 0, width, height, TRUE) ;
  if (atEnd)
  {
    Following = true ;
    ShowEnd () ;
  }
}

void MessagePaneNotify (const NMHDR *header)
{
  if (Sci == NULL || header == NULL || header->hwndFrom != Sci)
    return ;
  // Scintilla wraps lines as it paints them, so the end found by the last scroll can move further down: while the view
  // follows, every paint checks again. A scroll that changes nothing does not repaint, so this cannot loop.
  if (header->code == SCN_PAINTED && Following && !InUserInput && !EndInView ())
    ShowEnd () ;
}

//------------------------------------------------------------------------------------------------------------------------
// lines

void MessagePaneAddLine (MessagePaneKind kind, const char *text, size_t length)
{
  if (kind == mpkDivider && Lines > 0 && LastKind == mpkDivider)
  {
    // nothing to add, but an open line that was just closed must still go from the screen
    if (OpenChanged)
      Schedule () ;
    return ;
  }
  size_t before = Queue.size () ;
  if (Lines > 0)
    Queue += "\r\n" ;
  if (kind != mpkDivider && text != NULL)
    AppendUtf8 (Queue, text, length) ;
  QueuedLine q = { kind, Queue.size () - before } ;
  QueueLines.push_back (q) ;
  Lines++ ;
  LastKind = kind ;
  Schedule () ;
}

void MessagePaneSetOpenLine (MessagePaneKind kind, const char *text, size_t length)
{
  OpenActive = true ;
  OpenKind = kind ;
  OpenText.clear () ;
  if (kind != mpkDivider && text != NULL)
    AppendUtf8 (OpenText, text, length) ;
  OpenChanged = true ;
  Schedule () ;
}

void MessagePaneCloseOpenLine (MessagePaneKind kind, const char *text, size_t length)
{
  if (OpenActive || OpenShown)
  {
    OpenActive = false ;
    OpenText.clear () ;
    OpenChanged = true ;
  }
  MessagePaneAddLine (kind, text, length) ;
}

// for a carriage return: the text replaces the last complete line, which is updated in place
void MessagePaneReplaceLastLine (MessagePaneKind kind, const char *text, size_t length)
{
  std::string utf8 ;

  OpenActive = false ;
  OpenText.clear () ;
  OpenChanged = true ;
  if (Lines == 0)
  {
    MessagePaneAddLine (kind, text, length) ;
    return ;
  }
  FlushNow () ;
  if (Sci == NULL)
  {
    // no window yet: the last complete line is still in the queue. Once the window has gone, it may not be.
    if (!QueueLines.empty ())
    {
      Queue.resize (Queue.size () - QueueLines.back ().Length) ;
      QueueLines.pop_back () ;
      Lines-- ;
    }
    MessagePaneAddLine (kind, text, length) ;
    return ;
  }
  if (kind != mpkDivider && text != NULL)
    AppendUtf8 (utf8, text, length) ;
  sptr_t line = Lines - 1 ;
  sptr_t start = Call (SCI_POSITIONFROMLINE, line) ;
  Call (SCI_SETREADONLY, 0) ;
  Call (SCI_SETTARGETRANGE, start, Call (SCI_GETLINEENDPOSITION, line)) ;
  Call (SCI_REPLACETARGET, utf8.size (), (sptr_t) utf8.data ()) ;
  Call (SCI_STARTSTYLING, start) ;
  Call (SCI_SETSTYLING, utf8.size (), kind) ;
  if (kind == mpkDivider)
    Call (SCI_MARKERADD, line, MarkerDivider) ;
  else
    Call (SCI_MARKERDELETE, line, MarkerDivider) ;
  Call (SCI_SETREADONLY, 1) ;
  LastKind = kind ;
}

void MessagePaneClear (void)
{
  KillFlushTimer () ;
  Queue.clear () ;
  QueueLines.clear () ;
  Lines = 0 ;
  LastKind = mpkNormal ;
  OpenActive = OpenShown = OpenChanged = false ;
  OpenText.clear () ;
  Following = true ;
  if (Sci == NULL)
    return ;
  Call (SCI_SETREADONLY, 0) ;
  Call (SCI_CLEARALL) ;
  Call (SCI_MARKERDELETEALL, -1) ;
  Call (SCI_SETREADONLY, 1) ;
}

//------------------------------------------------------------------------------------------------------------------------
// batches

void MessagePaneBeginBatch (void)
{
  BatchDepth++ ;
}

void MessagePaneEndBatch (void)
{
  if (BatchDepth > 0 && --BatchDepth == 0 && (!Queue.empty () || OpenChanged))
    Schedule () ;
}

void MessagePaneFlush (void)
{
  FlushNow () ;
}

//------------------------------------------------------------------------------------------------------------------------
// reading

void MessagePaneCopy (bool allIfNoSelection)
{
  if (Sci == NULL)
    return ;
  FlushNow () ;
  if (Call (SCI_GETSELECTIONEMPTY) == 0)
    Call (SCI_COPY) ;
  else if (allIfNoSelection)
    Call (SCI_COPYRANGE, 0, Call (SCI_GETLENGTH)) ;
}

void MessagePaneSelectAll (void)
{
  if (Sci == NULL)
    return ;
  FlushNow () ;
  Call (SCI_SELECTALL) ;
}

bool MessagePaneHasSelection (void)
{
  return (Sci != NULL && Call (SCI_GETSELECTIONEMPTY) == 0) ;
}

bool MessagePaneIsEmpty (void)
{
  return (Sci == NULL ? Lines == 0 && !OpenActive : Call (SCI_GETLENGTH) == 0 && Queue.empty () && !OpenActive) ;
}

bool MessagePaneCaretPoint (POINT *point)
{
  if (Sci == NULL || point == NULL)
    return (false) ;
  sptr_t pos = Call (SCI_GETCURRENTPOS) ;
  point->x = (LONG) Call (SCI_POINTXFROMPOSITION, 0, pos) ;
  point->y = (LONG) (Call (SCI_POINTYFROMPOSITION, 0, pos) + Call (SCI_TEXTHEIGHT, Call (SCI_LINEFROMPOSITION, pos))) ;
  return (ClientToScreen (Sci, point) != FALSE) ;
}
