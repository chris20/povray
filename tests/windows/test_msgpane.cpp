//******************************************************************************
///
/// @file tests/windows/test_msgpane.cpp
///
/// Tests of the message pane in windows/cmedit/msgpane.cpp: the rule of a
/// divider, across the pane, and ending past the text with a fade while a
/// picture is shown under the text.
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

// Each group but the first creates the pane in a container window that is never shown (WS_POPUP, no ShowWindow),
// paints the pane's Scintilla window into a 32-bit DIB section with WM_PRINTCLIENT, reads the pixels and destroys the
// windows. No message is pumped. The pane is one per process (msgpane.h), so a group takes it down before it ends.
//
// The expected values come from msgpane.h: where a rule is drawn, how far its full part reaches and how it fades. What
// lies under a rule (the pane's background, or the picture over it) is read from the top pixel row of the rule's own
// line, which holds no rule: the rule is across the middle of the line.

#include <windows.h>

#include <math.h>
#include <stdint.h>
#include <string.h>
#include <string>
#include <vector>

#include "Scintilla.h"
#include "cmedit/msgpane.h"

#include "check.h"

namespace
{

const int ClientWidth = 900 ;
const int ClientHeight = 260 ;

const COLORREF Back = RGB (255, 255, 255) ;         // the pane's background
const COLORREF Fore = RGB (0, 0, 0) ;               // its text, and the divider's colour

//------------------------------------------------------------------------------------------------------------------------
// The host's picture: one colour everywhere, or none.

struct Picture
{
  bool        Has ;                                 // false: the function says there is no picture
  int         Red ;
  int         Green ;
  int         Blue ;
  int         Alpha ;
  int         Calls ;
} ;

int PictureFunction (sptr_t ptr, const struct Sci_Rectangle *rc, Sci_Position, unsigned char *pixels)
{
  Picture *p = (Picture *) ptr ;

  p->Calls++ ;
  if (!p->Has || rc->right <= rc->left || rc->bottom <= rc->top)
    return (0) ;
  size_t count = (size_t) (rc->right - rc->left) * (size_t) (rc->bottom - rc->top) ;
  for (size_t i = 0 ; i < count ; i++)
  {
    pixels [i * 4] = (unsigned char) p->Red ;
    pixels [i * 4 + 1] = (unsigned char) p->Green ;
    pixels [i * 4 + 2] = (unsigned char) p->Blue ;
    pixels [i * 4 + 3] = (unsigned char) p->Alpha ;
  }
  return (1) ;
}

//------------------------------------------------------------------------------------------------------------------------
// The pane, in a container that is never shown.

// Registers the Scintilla window class once for the process, unless the program has registered it already (as
// test_backdrop.cpp does; the class stays registered until the process ends).
bool ScintillaClass (void)
{
  WNDCLASSEXW wc = {} ;
  wc.cbSize = sizeof (wc) ;
  if (GetClassInfoExW (GetModuleHandleW (NULL), L"Scintilla", &wc))
    return (true) ;
  Scintilla_RegisterClasses (GetModuleHandleW (NULL)) ;
  return (GetClassInfoExW (GetModuleHandleW (NULL), L"Scintilla", &wc) != FALSE) ;
}

class Pane
{
public:
  HWND Container ;
  HWND Window ;                                     // the pane's Scintilla window
  int  Width ;                                      // its client area
  int  Height ;

  // The pane in Courier New 10, black on white, long lines wrapping at the window's edge.
  Pane (void) : Container (NULL), Window (NULL), Width (0), Height (0)
  {
    if (!ScintillaClass ())
      return ;
    Container = CreateWindowExW (0, L"STATIC", L"", WS_POPUP, 0, 0, ClientWidth, ClientHeight, NULL, NULL, GetModuleHandleW (NULL), NULL) ;
    if (Container == NULL || !MessagePaneCreate (Container))
      return ;
    Window = MessagePaneWindow () ;
    if (Window == NULL)
      return ;
    MessagePaneStyle style ;
    memset (&style, 0, sizeof (style)) ;
    style.FontName = "Courier New" ;
    style.FontSizeCenti = 1000 ;
    style.FontWeight = FW_NORMAL ;
    style.Wrap = true ;
    style.Background = Back ;
    for (int k = 0 ; k < mpkCount ; k++)
      style.Colours [k] = Fore ;
    style.HeaderWeight = MessagePaneDefaultHeaderWeight ;
    style.Indent = MessagePaneDefaultIndent ;
    MessagePaneSetStyle (&style) ;
    RECT r ;
    GetClientRect (Window, &r) ;
    Width = r.right ;
    Height = r.bottom ;
  }

  ~Pane ()
  {
    if (Window != NULL)
    {
      Send (SCI_SETBACKDROPFUNCTION, 0, 0) ;
      MessagePaneClear () ;
      MessagePaneDestroyed () ;
    }
    if (Container != NULL)
      DestroyWindow (Container) ;
  }

  sptr_t Send (unsigned int message, uptr_t wParam = 0, sptr_t lParam = 0)
  {
    return (SendMessageW (Window, message, wParam, lParam)) ;
  }

  void Set (Picture *p)
  {
    if (p == NULL)
      Send (SCI_SETBACKDROPFUNCTION, 0, 0) ;
    else
      Send (SCI_SETBACKDROPFUNCTION, (uptr_t) PictureFunction, (sptr_t) p) ;
  }

  // the container gets a new size, and the pane in it as the host tells it on the container's WM_SIZE
  void Resize (int width, int height)
  {
    SetWindowPos (Container, NULL, 0, 0, width, height, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE) ;
    MessagePaneResize (width, height) ;
    Measure () ;
  }

  // the client area as it now is (a scroll bar that came or went has changed it)
  void Measure (void)
  {
    RECT r ;
    GetClientRect (Window, &r) ;
    Width = r.right ;
    Height = r.bottom ;
  }

  // the text's left edge: after the margins and the blank left margin
  int Left (void)
  {
    int left = (int) Send (SCI_GETMARGINLEFT) ;
    for (int m = 0 ; m <= SC_MAX_MARGIN ; m++)
      left += (int) Send (SCI_GETMARGINWIDTHN, m) ;
    return (left) ;
  }

  // the text area's right edge: before the blank right margin
  int TextRight (void)
  {
    return (Width - (int) Send (SCI_GETMARGINRIGHT)) ;
  }

  int LineHeight (void)
  {
    return ((int) Send (SCI_TEXTHEIGHT, 0)) ;
  }

  int LineTop (int line)
  {
    return ((int) Send (SCI_POINTYFROMPOSITION, 0, Send (SCI_POSITIONFROMLINE, line))) ;
  }

  // where the text of a line that does not wrap ends
  int TextEnd (int line)
  {
    return ((int) Send (SCI_POINTXFROMPOSITION, 0, Send (SCI_GETLINEENDPOSITION, line))) ;
  }

  // the pixels a rule fades over: MessagePaneRuleFadeColumns columns, each the width of a digit in the default style
  int Fade (void)
  {
    return (MessagePaneRuleFadeColumns * (int) Send (SCI_TEXTWIDTH, STYLE_DEFAULT, (sptr_t) "0")) ;
  }

  // Paints the client area into a 32-bit top-down DIB section with WM_PRINTCLIENT. The section is filled with
  // magenta first, so that a pixel that was not painted shows. Pixels are 0x00RRGGBB.
  bool Capture (std::vector<uint32_t>& pixels)
  {
    pixels.clear () ;
    if (Window == NULL || Width <= 0 || Height <= 0)
      return (false) ;
    BITMAPINFO bi = {} ;
    bi.bmiHeader.biSize = sizeof (bi.bmiHeader) ;
    bi.bmiHeader.biWidth = Width ;
    bi.bmiHeader.biHeight = -Height ;
    bi.bmiHeader.biPlanes = 1 ;
    bi.bmiHeader.biBitCount = 32 ;
    bi.bmiHeader.biCompression = BI_RGB ;
    HDC screen = GetDC (NULL) ;
    HDC dc = CreateCompatibleDC (screen) ;
    ReleaseDC (NULL, screen) ;
    if (dc == NULL)
      return (false) ;
    void *bits = NULL ;
    HBITMAP bitmap = CreateDIBSection (dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0) ;
    if (bitmap == NULL || bits == NULL)
    {
      DeleteDC (dc) ;
      return (false) ;
    }
    HGDIOBJ old = SelectObject (dc, bitmap) ;
    uint32_t *p = (uint32_t *) bits ;
    for (int i = 0 ; i < Width * Height ; i++)
      p [i] = 0x00FF00FF ;
    SendMessageW (Window, WM_PRINTCLIENT, (WPARAM) dc, PRF_CLIENT) ;
    GdiFlush () ;
    pixels.resize ((size_t) Width * Height) ;
    for (int i = 0 ; i < Width * Height ; i++)
      pixels [i] = p [i] & 0x00FFFFFF ;
    SelectObject (dc, old) ;
    DeleteObject (bitmap) ;
    DeleteDC (dc) ;
    return (true) ;
  }

  uint32_t At (const std::vector<uint32_t>& pixels, int x, int y)
  {
    return (pixels [(size_t) y * Width + x]) ;
  }
} ;

MessagePaneId AddText (const char *text)
{
  MessagePaneLine line ;

  memset (&line, 0, sizeof (line)) ;
  line.Kind = mpkNormal ;
  return (MessagePaneAddLine (&line, text, strlen (text))) ;
}

MessagePaneId AddRule (void)
{
  MessagePaneLine line ;

  memset (&line, 0, sizeof (line)) ;
  line.Kind = mpkDivider ;
  return (MessagePaneAddLine (&line, "", 0)) ;
}

int Channel (uint32_t pixel, int shift)
{
  return ((int) ((pixel >> shift) & 255)) ;
}

// a channel of top with alpha over bottom, not premultiplied
double Over (int top, int alpha, int bottom)
{
  return ((top * alpha + bottom * (255 - alpha)) / 255.0) ;
}

// a pixel of the DIB for a colour: 0x00RRGGBB
uint32_t Dib (COLORREF c)
{
  return (((uint32_t) GetRValue (c) << 16) | ((uint32_t) GetGValue (c) << 8) | (uint32_t) GetBValue (c)) ;
}

// The pixels of one part of a rule: how many were looked at, how many are not as expected, and the first of those.
struct Part
{
  int         Compared ;
  int         Differ ;
  int         X ;
  int         Y ;
  uint32_t    Got ;

  Part (void) : Compared (0), Differ (0), X (-1), Y (-1), Got (0) {}

  void Add (int x, int y, uint32_t got, bool same)
  {
    Compared++ ;
    if (!same && Differ++ == 0)
    {
      X = x ;
      Y = y ;
      Got = got ;
    }
  }
} ;

void Report (const char *what, int line, const char *part, const Part& p, bool expected)
{
  CHECK_CONTEXT ("%s, line %d, %s: %d pixels, %d not as expected, the first at (%d, %d) with %06x", what, line, part,
                 p.Compared, p.Differ, p.X, p.Y, (unsigned) p.Got) ;
  if (expected)
    CHECK (p.Compared > 0) ;
  CHECK_EQ (p.Differ, 0) ;
}

// The rule of the divider in document line Line, in a capture: its pixel rows are across the middle of the line; from
// the text's left edge to FullEnd it has the colour Rule; over the next Fade pixels it fades into what lies under it,
// as MessagePaneRuleAlpha says; beyond that, and from Limit on (where the text area ends), there is no rule. With
// Fade 0 and FullEnd at the window's right edge it is a rule across the pane.
void CheckRule (const char *what, Pane& pane, const std::vector<uint32_t>& pixels, int line, uint32_t rule, int fullEnd,
                int fade, int limit)
{
  int               top = pane.LineTop (line) ;
  int               height = pane.LineHeight () ;
  int               left = pane.Left () ;
  std::vector<int>  rows ;
  Part              full ;
  Part              fading ;
  Part              beyond ;

  for (int y = top ; y < top + height ; y++)
    if (pane.At (pixels, left, y) != pane.At (pixels, left, top))
      rows.push_back (y) ;
  CHECK_CONTEXT ("%s, line %d: the rule's pixel rows (%d of them, the line's top at %d and its height %d)", what, line,
                 (int) rows.size (), top, height) ;
  if (!CHECK (rows.size () >= 1 && rows.size () <= 4))
    return ;
  CHECK_EQ (rows.back () - rows.front () + 1, (int) rows.size ()) ;
  CHECK_EQ (rows.front (), top + (height - (int) rows.size ()) / 2) ;
  for (size_t i = 0 ; i < rows.size () ; i++)
  {
    int y = rows [i] ;
    for (int x = left ; x < pane.Width ; x++)
    {
      uint32_t got = pane.At (pixels, x, y) ;
      uint32_t under = pane.At (pixels, x, top) ;
      if (x < fullEnd && x < limit)
        full.Add (x, y, got, got == rule) ;
      else if (x < fullEnd + fade && x < limit)
      {
        int alpha = MessagePaneRuleAlpha (x - fullEnd + 1, fade) ;
        bool same = true ;
        for (int shift = 0 ; shift <= 16 ; shift += 8)
          if (fabs (Channel (got, shift) - Over (Channel (rule, shift), alpha, Channel (under, shift))) > 2.0)
            same = false ;
        fading.Add (x, y, got, same) ;
      }
      else
        beyond.Add (x, y, got, got == under) ;
    }
  }
  Report (what, line, "the full part", full, true) ;
  Report (what, line, "the fading part", fading, fade > 0 && fullEnd < limit) ;
  Report (what, line, "beyond the rule", beyond, fullEnd + fade < pane.Width || limit < pane.Width) ;
}

// the colour of the rule across the pane: of the first pixel of the rule in line Line that is not the background's
uint32_t RuleColour (Pane& pane, const std::vector<uint32_t>& pixels, int line)
{
  int top = pane.LineTop (line) ;
  int left = pane.Left () ;

  for (int y = top ; y < top + pane.LineHeight () ; y++)
    if (pane.At (pixels, left, y) != pane.At (pixels, left, top))
      return (pane.At (pixels, left, y)) ;
  return (pane.At (pixels, left, top)) ;
}

// three lines of text with a rule after the first and the second: the rules are document lines 1 and 3
const int WidestLine = 2 ;

void FillThree (void)
{
  AddText ("A short line") ;
  AddRule () ;
  AddText ("The widest line of the text shown in this test") ;
  AddRule () ;
  AddText ("The end") ;
  MessagePaneFlush () ;
}

}

//------------------------------------------------------------------------------------------------------------------------

TEST_GROUP (MessagePaneRuleAlphaValues)
{
  // the ends
  CHECK_EQ (MessagePaneRuleAlpha (0, 3), 255) ;
  CHECK_EQ (MessagePaneRuleAlpha (-5, 3), 255) ;
  CHECK_EQ (MessagePaneRuleAlpha (4, 3), 0) ;
  CHECK_EQ (MessagePaneRuleAlpha (1000, 3), 0) ;
  // a fade over 3 pixels: t is 1/4, 2/4 and 3/4, s is 10/64, 32/64 and 54/64, and 255 (1 - s) is 215.16, 127.5 (which
  // rounds up) and 39.84
  CHECK_EQ (MessagePaneRuleAlpha (1, 3), 215) ;
  CHECK_EQ (MessagePaneRuleAlpha (2, 3), 128) ;
  CHECK_EQ (MessagePaneRuleAlpha (3, 3), 40) ;
  // no fade: a hard edge
  CHECK_EQ (MessagePaneRuleAlpha (0, 0), 255) ;
  CHECK_EQ (MessagePaneRuleAlpha (1, 0), 0) ;
  CHECK_EQ (MessagePaneRuleAlpha (1, -7), 0) ;

  // the rule itself, for fades of many lengths; a value that falls within a millionth of a half may round either way
  // in floating point, so both neighbors are accepted there
  static const int fades [] = { 1, 2, 5, 16, 96, 112, 128, 192, 480, 2000 } ;
  for (size_t i = 0 ; i < sizeof (fades) / sizeof (fades [0]) ; i++)
  {
    int fade = fades [i] ;
    int wrong = 0 ;
    int firstWrong = -1 ;
    int rises = 0 ;
    int previous = 255 ;
    for (int d = 1 ; d <= fade ; d++)
    {
      double t = (double) d / (fade + 1) ;
      double value = 255.0 * (1.0 - t * t * (3.0 - 2.0 * t)) ;
      int low = (int) floor (value + 0.5 - 1e-6) ;
      int high = (int) floor (value + 0.5 + 1e-6) ;
      int got = MessagePaneRuleAlpha (d, fade) ;
      if ((got != low && got != high) && wrong++ == 0)
        firstWrong = d ;
      if (got > previous)
        rises++ ;
      previous = got ;
    }
    CHECK_CONTEXT ("a fade over %d pixels: %d values are not the rule's, the first at distance %d", fade, wrong, firstWrong) ;
    CHECK_EQ (wrong, 0) ;
    CHECK_CONTEXT ("a fade over %d pixels: it never gets stronger with the distance", fade) ;
    CHECK_EQ (rises, 0) ;
  }
}

// Without a backdrop function a rule crosses the pane, from the text's left edge to the window's right edge.
TEST_GROUP (MessagePaneRuleAcross)
{
  Pane                  pane ;
  std::vector<uint32_t> pixels ;

  if (!CHECK (pane.Window != NULL))
    return ;
  FillThree () ;
  if (!CHECK (pane.Capture (pixels)))
    return ;
  uint32_t rule = RuleColour (pane, pixels, 1) ;
  CHECK (rule != Dib (Back)) ;
  CheckRule ("no backdrop function", pane, pixels, 1, rule, pane.Width, 0, pane.Width) ;
  CheckRule ("no backdrop function", pane, pixels, 3, rule, pane.Width, 0, pane.Width) ;
}

// With a backdrop function a rule is full as far as the widest text in view and then fades out: over an opaque
// picture, over a faint one, and over the pane's own background where the function gives no picture.
TEST_GROUP (MessagePaneRuleFades)
{
  Pane                  pane ;
  std::vector<uint32_t> pixels ;
  Picture               picture = { true, 40, 90, 200, 255, 0 } ;

  if (!CHECK (pane.Window != NULL))
    return ;
  FillThree () ;
  if (!CHECK (pane.Capture (pixels)))
    return ;
  uint32_t rule = RuleColour (pane, pixels, 1) ;
  int end = pane.TextEnd (WidestLine) ;
  int fade = pane.Fade () ;
  // the test's own premises: the widest line is wider than the least full part, and the fade ends inside the window
  CHECK (fade > 0) ;
  CHECK (end > pane.Left () + fade) ;
  CHECK (end + fade + 20 < pane.TextRight ()) ;

  pane.Set (&picture) ;
  if (!CHECK (pane.Capture (pixels)))
    return ;
  // the host's function is still asked, and its picture shows: under the rule's line, and right of a line's text
  CHECK (picture.Calls > 0) ;
  CHECK_EQ (pane.At (pixels, pane.TextRight () - 2, pane.LineTop (1)), Dib (RGB (40, 90, 200))) ;
  CHECK_EQ (pane.At (pixels, pane.TextRight () - 2, pane.LineTop (0) + 1), Dib (RGB (40, 90, 200))) ;
  CheckRule ("an opaque picture", pane, pixels, 1, rule, end, fade, pane.TextRight ()) ;
  CheckRule ("an opaque picture", pane, pixels, 3, rule, end, fade, pane.TextRight ()) ;

  picture.Alpha = 64 ;
  if (!CHECK (pane.Capture (pixels)))
    return ;
  // a quarter of the picture over the white background: neither of the two
  uint32_t under = pane.At (pixels, pane.TextRight () - 2, pane.LineTop (1)) ;
  CHECK (under != Dib (Back) && under != Dib (RGB (40, 90, 200))) ;
  CheckRule ("a faint picture", pane, pixels, 1, rule, end, fade, pane.TextRight ()) ;
  CheckRule ("a faint picture", pane, pixels, 3, rule, end, fade, pane.TextRight ()) ;

  picture.Has = false ;
  if (!CHECK (pane.Capture (pixels)))
    return ;
  CHECK_EQ (pane.At (pixels, pane.TextRight () - 2, pane.LineTop (1)), Dib (Back)) ;
  CheckRule ("a function with no picture", pane, pixels, 1, rule, end, fade, pane.TextRight ()) ;
  CheckRule ("a function with no picture", pane, pixels, 3, rule, end, fade, pane.TextRight ()) ;
}

// Where the full part ends: never before MessagePaneRuleFadeColumns columns; at the text area's right edge when a line
// in view wraps; and across the pane again once the backdrop function is taken away.
TEST_GROUP (MessagePaneRuleEnds)
{
  std::vector<uint32_t> pixels ;
  Picture               picture = { true, 40, 90, 200, 255, 0 } ;

  {
    Pane pane ;
    if (!CHECK (pane.Window != NULL))
      return ;
    AddText ("ab") ;
    AddRule () ;
    MessagePaneFlush () ;
    if (!CHECK (pane.Capture (pixels)))
      return ;
    uint32_t rule = RuleColour (pane, pixels, 1) ;
    int fade = pane.Fade () ;
    CHECK (pane.TextEnd (0) < pane.Left () + fade) ;
    pane.Set (&picture) ;
    if (!CHECK (pane.Capture (pixels)))
      return ;
    CheckRule ("a text of two letters", pane, pixels, 1, rule, pane.Left () + fade, fade, pane.TextRight ()) ;
  }

  {
    Pane pane ;
    if (!CHECK (pane.Window != NULL))
      return ;
    std::string longLine ;
    for (int i = 0 ; i < 40 ; i++)
      longLine += "wrapped " ;
    AddText (longLine.c_str ()) ;
    AddRule () ;
    MessagePaneFlush () ;
    if (!CHECK (pane.Capture (pixels)))
      return ;
    // the long line takes more than one display line, and the rule's line follows it
    CHECK (pane.Send (SCI_WRAPCOUNT, 0) > 1) ;
    uint32_t rule = RuleColour (pane, pixels, 1) ;
    pane.Set (&picture) ;
    if (!CHECK (pane.Capture (pixels)))
      return ;
    CheckRule ("a line that wraps", pane, pixels, 1, rule, pane.TextRight (), pane.Fade (), pane.TextRight ()) ;

    // the function taken away: across the pane, over the right margin too
    pane.Set (NULL) ;
    if (!CHECK (pane.Capture (pixels)))
      return ;
    CheckRule ("the function taken away", pane, pixels, 1, rule, pane.Width, 0, pane.Width) ;
  }
}

// A rule is drawn in its divider's own line however the lines lie when Scintilla draws them. Scintilla wraps lines as
// it paints: once the pane is narrower, the long line above the rule takes more display lines in the very paint that
// follows, so the rule's line is lower in that paint than it was when the paint began.
TEST_GROUP (MessagePaneRuleKeepsItsLine)
{
  Pane                  pane ;
  std::vector<uint32_t> pixels ;
  Picture               picture = { true, 40, 90, 200, 255, 0 } ;

  if (!CHECK (pane.Window != NULL))
    return ;
  std::string longLine ;
  for (int i = 0 ; i < 9 ; i++)
    longLine += "123456789 " ;
  AddText (longLine.c_str ()) ;
  AddRule () ;
  AddText ("The end") ;
  MessagePaneFlush () ;
  if (!CHECK (pane.Capture (pixels)))
    return ;
  uint32_t rule = RuleColour (pane, pixels, 1) ;
  pane.Set (&picture) ;
  if (!CHECK (pane.Capture (pixels)))
    return ;
  // the test's own premise: the long line fits the pane as it is
  CHECK_EQ ((int) pane.Send (SCI_WRAPCOUNT, 0), 1) ;
  int before = pane.LineTop (1) ;
  int height = pane.LineHeight () ;
  CheckRule ("the pane at its first width", pane, pixels, 1, rule, pane.TextEnd (0), pane.Fade (), pane.TextRight ()) ;

  pane.Resize (ClientWidth / 2, ClientHeight) ;
  // and a premise: nothing has wrapped the line yet, so the paint that follows begins with the rule's line where it was
  CHECK_EQ (pane.LineTop (1), before) ;
  if (!CHECK (pane.Capture (pixels)))
    return ;
  CHECK (pane.Send (SCI_WRAPCOUNT, 0) > 1) ;
  CHECK (pane.LineTop (1) > before) ;
  CheckRule ("the paint in which the line above wraps", pane, pixels, 1, rule, pane.TextRight (), pane.Fade (), pane.TextRight ()) ;
  // nothing of a rule where its line was: right of the text that is there now, the picture shows across the middle
  CHECK_EQ (pane.At (pixels, pane.TextRight () - 2, before + (height - 1) / 2), Dib (RGB (40, 90, 200))) ;
  CHECK_EQ (pane.At (pixels, pane.TextRight () - 2, before + height / 2), Dib (RGB (40, 90, 200))) ;
}

// The widest text in view is that of the lines in view: a line that lies wholly below the window's bottom edge does
// not lengthen the rules, and a line of which a part is in view does.
TEST_GROUP (MessagePaneRuleMeasuresWhatIsInView)
{
  Pane                  pane ;
  std::vector<uint32_t> pixels ;
  Picture               picture = { true, 40, 90, 200, 255, 0 } ;

  if (!CHECK (pane.Window != NULL))
    return ;
  // document lines: 0 text, 1 a rule, 2 and 3 text, 4 a wide line, 5 text
  AddText ("one") ;
  AddRule () ;
  AddText ("two") ;
  AddText ("three") ;
  AddText ("a line that is a good deal wider than any of the others in this pane") ;
  AddText ("six") ;
  MessagePaneFlush () ;
  if (!CHECK (pane.Capture (pixels)))
    return ;
  uint32_t rule = RuleColour (pane, pixels, 1) ;
  int height = pane.LineHeight () ;
  int fade = pane.Fade () ;
  pane.Set (&picture) ;

  // the window four lines high, showing the document from its start: the wide line is the first one out of view
  pane.Resize (ClientWidth, 4 * height) ;
  pane.Send (SCI_SETFIRSTVISIBLELINE, 0) ;
  if (!CHECK (pane.Capture (pixels)))
    return ;
  pane.Measure () ;                                 // a scroll bar has come
  if (!CHECK (pane.Capture (pixels)))
    return ;
  // the test's own premises
  CHECK_EQ ((int) pane.Send (SCI_GETFIRSTVISIBLELINE), 0) ;
  CHECK_EQ (pane.Height, 4 * height) ;
  CHECK (pane.LineTop (4) >= pane.Height) ;
  CHECK (pane.TextEnd (3) < pane.Left () + fade) ;
  CHECK (pane.TextEnd (4) > pane.Left () + fade) ;
  CHECK (pane.TextEnd (4) + fade + 20 < pane.TextRight ()) ;
  CheckRule ("the wide line below the view", pane, pixels, 1, rule, pane.Left () + fade, fade, pane.TextRight ()) ;

  // half a line more: a part of the wide line is in view
  pane.Resize (ClientWidth, 4 * height + height / 2) ;
  pane.Send (SCI_SETFIRSTVISIBLELINE, 0) ;
  if (!CHECK (pane.Capture (pixels)))
    return ;
  pane.Measure () ;
  if (!CHECK (pane.Capture (pixels)))
    return ;
  CHECK_EQ ((int) pane.Send (SCI_GETFIRSTVISIBLELINE), 0) ;
  CHECK (pane.LineTop (4) < pane.Height) ;
  CheckRule ("a part of the wide line in view", pane, pixels, 1, rule, pane.TextEnd (4), fade, pane.TextRight ()) ;
}
