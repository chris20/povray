//******************************************************************************
///
/// @file tests/windows/test_backdrop.cpp
///
/// Tests of Scintilla's backdrop function (SCI_SETBACKDROPFUNCTION).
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

// Each group creates a Scintilla window that is never shown (WS_POPUP, no ShowWindow), paints it into a 32-bit
// DIB section with WM_PRINTCLIENT, reads the pixels and destroys the window. No message is pumped. The expected
// values come from the contract of SCI_SETBACKDROPFUNCTION (Scintilla.h) and from Scintilla's documented
// geometry: the text area starts after the blank left margin (SCI_SETMARGINLEFT) and the margins
// (SCI_SETMARGINWIDTHN) and ends before the blank right margin (SCI_SETMARGINRIGHT); display line k from the
// first visible line has its top at k * SCI_TEXTHEIGHT.
//
// Technologies: SC_TECHNOLOGY_DEFAULT (GDI) and SC_TECHNOLOGY_DIRECTWRITEDC (Direct2D drawing into the DC given
// to it). SC_TECHNOLOGY_DIRECTWRITE draws to a render target bound to the window itself, not to the DC of
// WM_PRINTCLIENT, so its pixels cannot be read from a memory bitmap: it is not tested here.

#include <windows.h>

#include <stdint.h>
#include <stdio.h>
#include <cmath>
#include <string>
#include <vector>

#include "Scintilla.h"

#include "check.h"

namespace
{

// The client size. Both are under 256, so that a coded image can put a pixel's row and column into one byte each.
const int ClientWidth = 240 ;
const int ClientHeight = 200 ;

struct Colour
{
  int r ;
  int g ;
  int b ;
} ;

const Colour Back  = {  32,  64,  96 } ;    // the default style's background
const Colour Fore  = { 255, 255, 255 } ;    // the default style's text
const Colour Image = { 224, 160,  16 } ;    // a solid backdrop image
const Colour Band  = {   0, 200, 120 } ;    // selection and caret line

const unsigned CodedBlue = 77 ;             // the blue of every pixel of a coded image

COLORREF Ref (Colour c)
{
  return (RGB (c.r, c.g, c.b)) ;
}

// an SC_ELEMENT_ colour: 0xAABBGGRR
sptr_t RefAlpha (Colour c, int alpha)
{
  return ((sptr_t) ((unsigned) Ref (c) | ((unsigned) alpha << 24))) ;
}

// a pixel of the 32-bit DIB: 0x00RRGGBB
uint32_t Dib (Colour c)
{
  return (((uint32_t) c.r << 16) | ((uint32_t) c.g << 8) | (uint32_t) c.b) ;
}

uint32_t Coded (int x, int y)
{
  return (((uint32_t) (y & 255) << 16) | ((uint32_t) (x & 255) << 8) | CodedBlue) ;
}

//------------------------------------------------------------------------------------------------------------------------
// The backdrop function: records every rectangle and fills the image as asked.

enum ImageKind
{
  ImageSolid,     // every pixel Fill with Alpha
  ImageHalf,      // every pixel from the middle column on Fill with Alpha; to the left of it nothing
  ImageCoded      // the pixel at window column x and row y is red y, green x, blue CodedBlue, alpha 255
} ;

struct Backdrop
{
  ImageKind                   Kind ;
  Colour                      Fill ;
  int                         Alpha ;
  int                         Result ;
  std::vector<Sci_Rectangle>  Calls ;
  std::vector<int>            Lines ;             // the line each call was given
  int                         NotZeroOnEntry ;    // calls whose buffer held a byte that was not zero
  int                         Empty ;             // calls with an empty rectangle

  Backdrop (void) : Kind (ImageSolid), Fill (Image), Alpha (255), Result (1), NotZeroOnEntry (0), Empty (0) {}
} ;

int BackdropFunction (sptr_t ptr, const struct Sci_Rectangle *rc, Sci_Position line, unsigned char *pixels)
{
  Backdrop *b = (Backdrop *) ptr ;
  b->Calls.push_back (*rc) ;
  b->Lines.push_back ((int) line) ;
  const int width = rc->right - rc->left ;
  const int height = rc->bottom - rc->top ;
  if (width <= 0 || height <= 0)
  {
    b->Empty++ ;
    return (0) ;
  }
  const size_t bytes = (size_t) width * height * 4 ;
  for (size_t i = 0 ; i < bytes ; i++)
  {
    if (pixels [i] != 0)
    {
      b->NotZeroOnEntry++ ;
      break ;
    }
  }
  for (int y = 0 ; y < height ; y++)
  {
    for (int x = 0 ; x < width ; x++)
    {
      unsigned char *p = pixels + ((size_t) y * width + x) * 4 ;
      if (b->Kind == ImageCoded)
      {
        p [0] = (unsigned char) ((rc->top + y) & 255) ;
        p [1] = (unsigned char) ((rc->left + x) & 255) ;
        p [2] = (unsigned char) CodedBlue ;
        p [3] = 255 ;
      }
      else
      {
        p [0] = (unsigned char) b->Fill.r ;
        p [1] = (unsigned char) b->Fill.g ;
        p [2] = (unsigned char) b->Fill.b ;
        p [3] = (unsigned char) (b->Kind == ImageHalf && rc->left + x < ClientWidth / 2 ? 0 : b->Alpha) ;
      }
    }
  }
  return (b->Result) ;
}

std::string Text (const Sci_Rectangle& r)
{
  char buffer [80] ;
  snprintf (buffer, sizeof (buffer), "(%d, %d, %d, %d)", r.left, r.top, r.right, r.bottom) ;
  return (buffer) ;
}

std::string Text (const std::vector<int>& values)
{
  std::string text ;
  for (size_t i = 0 ; i < values.size () ; i++)
    text += (i == 0 ? "" : " ") + std::to_string (values [i]) ;
  return (text) ;
}

//------------------------------------------------------------------------------------------------------------------------
// A Scintilla window that is never shown.

// Registers the Scintilla window class once for the process, unless the program has registered it already. The
// class stays registered until the process ends: releasing it would also release Scintilla's platform state, which
// Scintilla sets up only once per process.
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
  HWND Window ;

  // A pane of ClientWidth by ClientHeight with no scroll bars, no margins, an invisible caret, the default style in
  // Fore on Back in Courier New 10 without antialiasing, holding text.
  Pane (int technology, const char *text) : Window (NULL)
  {
    if (!ScintillaClass ())
      return ;
    Window = CreateWindowExW (0, L"Scintilla", L"", WS_POPUP, 0, 0, ClientWidth, ClientHeight, NULL, NULL, GetModuleHandleW (NULL), NULL) ;
    if (Window == NULL)
      return ;
    Send (SCI_SETVSCROLLBAR, 0) ;
    Send (SCI_SETHSCROLLBAR, 0) ;
    SetWindowPos (Window, NULL, 0, 0, ClientWidth, ClientHeight, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE) ;
    if (technology != SC_TECHNOLOGY_DEFAULT)
      Send (SCI_SETTECHNOLOGY, technology) ;
    Send (SCI_STYLESETFONT, STYLE_DEFAULT, (sptr_t) "Courier New") ;
    Send (SCI_STYLESETSIZE, STYLE_DEFAULT, 10) ;
    Send (SCI_STYLESETFORE, STYLE_DEFAULT, Ref (Fore)) ;
    Send (SCI_STYLESETBACK, STYLE_DEFAULT, Ref (Back)) ;
    Send (SCI_STYLECLEARALL) ;
    Send (SCI_SETFONTQUALITY, SC_EFF_QUALITY_NON_ANTIALIASED) ;
    const int margins = (int) Send (SCI_GETMARGINS) ;
    for (int m = 0 ; m < margins ; m++)
      Send (SCI_SETMARGINWIDTHN, m, 0) ;
    Send (SCI_SETMARGINLEFT, 0, 0) ;
    Send (SCI_SETMARGINRIGHT, 0, 0) ;
    Send (SCI_SETCARETSTYLE, CARETSTYLE_INVISIBLE) ;
    Send (SCI_SETTEXT, 0, (sptr_t) text) ;
    Send (SCI_GOTOPOS, 0) ;
  }

  ~Pane ()
  {
    if (Window != NULL)
      DestroyWindow (Window) ;
  }

  sptr_t Send (unsigned int message, uptr_t wParam = 0, sptr_t lParam = 0)
  {
    return (SendMessageW (Window, message, wParam, lParam)) ;
  }

  void Set (Backdrop *b)
  {
    if (b == NULL)
      Send (SCI_SETBACKDROPFUNCTION, 0, 0) ;
    else
      Send (SCI_SETBACKDROPFUNCTION, (uptr_t) BackdropFunction, (sptr_t) b) ;
  }

  // the text area's left and right, from the documented margins
  int TextLeft (void)
  {
    int left = (int) Send (SCI_GETMARGINLEFT) ;
    const int margins = (int) Send (SCI_GETMARGINS) ;
    for (int m = 0 ; m < margins ; m++)
      left += (int) Send (SCI_GETMARGINWIDTHN, m) ;
    return (left) ;
  }

  int TextRight (void)
  {
    return (ClientWidth - (int) Send (SCI_GETMARGINRIGHT)) ;
  }

  int LineHeight (void)
  {
    return ((int) Send (SCI_TEXTHEIGHT, 0)) ;
  }

  // Paints the client area into a 32-bit top-down DIB section with WM_PRINTCLIENT. The section is filled with
  // magenta first, so that a pixel Scintilla did not paint shows. Pixels are 0x00RRGGBB.
  bool Capture (std::vector<uint32_t>& pixels)
  {
    pixels.clear () ;
    BITMAPINFO bi = {} ;
    bi.bmiHeader.biSize = sizeof (bi.bmiHeader) ;
    bi.bmiHeader.biWidth = ClientWidth ;
    bi.bmiHeader.biHeight = -ClientHeight ;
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
    for (int i = 0 ; i < ClientWidth * ClientHeight ; i++)
      p [i] = 0x00FF00FF ;
    SendMessageW (Window, WM_PRINTCLIENT, (WPARAM) dc, PRF_CLIENT) ;
    GdiFlush () ;
    pixels.resize ((size_t) ClientWidth * ClientHeight) ;
    for (int i = 0 ; i < ClientWidth * ClientHeight ; i++)
      pixels [i] = p [i] & 0x00FFFFFF ;
    SelectObject (dc, old) ;
    DeleteObject (bitmap) ;
    DeleteDC (dc) ;
    return (true) ;
  }
} ;

uint32_t At (const std::vector<uint32_t>& pixels, int x, int y)
{
  return (pixels [(size_t) y * ClientWidth + x]) ;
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

// The result of comparing a region of pixels: how many were compared, how many differ, and the first that differs.
struct Comparison
{
  int       Compared ;
  int       Differ ;
  int       X ;
  int       Y ;
  uint32_t  Got ;
  uint32_t  Want ;

  Comparison (void) : Compared (0), Differ (0), X (-1), Y (-1), Got (0), Want (0) {}

  void Add (int x, int y, uint32_t got, uint32_t want, bool same)
  {
    Compared++ ;
    if (!same && Differ++ == 0)
    {
      X = x ;
      Y = y ;
      Got = got ;
      Want = want ;
    }
  }

  std::string First (void) const
  {
    char buffer [120] ;
    if (Differ == 0)
      return ("none differ") ;
    snprintf (buffer, sizeof (buffer), "first at (%d, %d): 0x%06X, expected 0x%06X", X, Y, (unsigned) Got, (unsigned) Want) ;
    return (buffer) ;
  }
} ;

// Every pixel of the rectangle compared with a colour: exactly, or each channel within tolerance of the mix
// top over bottom with alpha. Pixels for which skip says so (plain capture not equal to only) are left out.
struct Mix
{
  Colour  Top ;
  int     Alpha ;
  Colour  Bottom ;
} ;

bool NearMix (uint32_t got, const Mix& m, double tolerance)
{
  return (std::fabs (Channel (got, 16) - Over (m.Top.r, m.Alpha, m.Bottom.r)) <= tolerance &&
          std::fabs (Channel (got, 8)  - Over (m.Top.g, m.Alpha, m.Bottom.g)) <= tolerance &&
          std::fabs (Channel (got, 0)  - Over (m.Top.b, m.Alpha, m.Bottom.b)) <= tolerance) ;
}

uint32_t RoundMix (const Mix& m)
{
  Colour c = { (int) (Over (m.Top.r, m.Alpha, m.Bottom.r) + 0.5), (int) (Over (m.Top.g, m.Alpha, m.Bottom.g) + 0.5),
               (int) (Over (m.Top.b, m.Alpha, m.Bottom.b) + 0.5) } ;
  return (Dib (c)) ;
}

// Compares the pixels of got in the rectangle whose pixel in plain is where, with the mix m.
Comparison CompareMix (const std::vector<uint32_t>& got, const std::vector<uint32_t>& plain, uint32_t where,
                       int left, int top, int right, int bottom, const Mix& m, double tolerance)
{
  Comparison c ;
  for (int y = top ; y < bottom && y < ClientHeight ; y++)
    for (int x = left ; x < right ; x++)
      if (At (plain, x, y) == where)
        c.Add (x, y, At (got, x, y), RoundMix (m), NearMix (At (got, x, y), m, tolerance)) ;
  return (c) ;
}

// Compares every pixel of the rectangle in two captures.
Comparison CompareSame (const std::vector<uint32_t>& got, const std::vector<uint32_t>& want, int left, int top, int right, int bottom)
{
  Comparison c ;
  for (int y = top ; y < bottom ; y++)
    for (int x = left ; x < right ; x++)
      c.Add (x, y, At (got, x, y), At (want, x, y), At (got, x, y) == At (want, x, y)) ;
  return (c) ;
}

// The tolerance for a blend: Scintilla premultiplies the image's channels by alpha with integer division (up to one
// low), and the platform's blend (GDI AlphaBlend or Direct2D) rounds its own fixed-point arithmetic (up to one more).
const double BlendTolerance = 2.0 ;

// The technologies tested; a Direct2D pane that cannot be read from a memory DC is reported and left out.
const int Technologies [] = { SC_TECHNOLOGY_DEFAULT, SC_TECHNOLOGY_DIRECTWRITEDC } ;

const char *TechnologyName (int technology)
{
  return (technology == SC_TECHNOLOGY_DEFAULT ? "GDI" : "DirectWriteDC") ;
}

// Creates the pane and captures it once without a function. False, with a note printed, if the technology cannot
// be used here; the window was made and the capture worked are checked.
bool Ready (Pane& pane, int technology, std::vector<uint32_t>& plain)
{
  CHECK_CONTEXT ("%s: creating the pane", TechnologyName (technology)) ;
  if (!CHECK (pane.Window != NULL))
    return (false) ;
  RECT rc ;
  GetClientRect (pane.Window, &rc) ;
  if (!CHECK_EQ (rc.right - rc.left, ClientWidth) || !CHECK_EQ (rc.bottom - rc.top, ClientHeight))
    return (false) ;
  if (technology != SC_TECHNOLOGY_DEFAULT && pane.Send (SCI_GETTECHNOLOGY) != technology)
  {
    printf ("note: %s is not available in this process; its checks are skipped\n", TechnologyName (technology)) ;
    return (false) ;
  }
  if (!CHECK (pane.Capture (plain)))
    return (false) ;
  // the bottom right pixel is in the text area, below any text of the documents used here
  if (At (plain, ClientWidth - 1, ClientHeight - 1) != Dib (Back))
  {
    if (technology != SC_TECHNOLOGY_DEFAULT)
    {
      printf ("note: %s does not draw into a memory DC in this process; its checks are skipped\n", TechnologyName (technology)) ;
      return (false) ;
    }
    CHECK_EQ (At (plain, ClientWidth - 1, ClientHeight - 1), Dib (Back)) ;
    return (false) ;
  }
  return (true) ;
}

const char *ShortText = "ab\ncd\n\nef" ;

//------------------------------------------------------------------------------------------------------------------------
// No function, a function that returns zero, and a function removed: the pane paints as without the hook.

TEST_GROUP (BackdropOff)
{
  for (size_t t = 0 ; t < sizeof (Technologies) / sizeof (Technologies [0]) ; t++)
  {
    const int technology = Technologies [t] ;
    for (int buffered = 1 ; buffered >= 0 ; buffered--)
    {
      Pane pane (technology, "") ;
      std::vector<uint32_t> plain ;
      if (!Ready (pane, technology, plain))
        continue ;
      pane.Send (SCI_SETBUFFEREDDRAW, buffered) ;
      pane.Capture (plain) ;

      CHECK_CONTEXT ("%s, buffered %d: an empty document without a function is the background everywhere", TechnologyName (technology), buffered) ;
      Mix background = { Back, 255, Back } ;
      Comparison c = CompareMix (plain, plain, Dib (Back), 0, 0, ClientWidth, ClientHeight, background, 0) ;
      CHECK_EQ (c.Compared, ClientWidth * ClientHeight) ;

      pane.Send (SCI_SETTEXT, 0, (sptr_t) ShortText) ;
      pane.Capture (plain) ;

      Backdrop zero ;
      zero.Result = 0 ;
      pane.Set (&zero) ;
      std::vector<uint32_t> got ;
      pane.Capture (got) ;
      CHECK_CONTEXT ("%s, buffered %d: a function that returns 0 draws nothing (%s)", TechnologyName (technology), buffered, CompareSame (got, plain, 0, 0, ClientWidth, ClientHeight).First ().c_str ()) ;
      CHECK (zero.Calls.size () > 0) ;
      CHECK_EQ (CompareSame (got, plain, 0, 0, ClientWidth, ClientHeight).Differ, 0) ;

      Backdrop opaque ;
      pane.Set (&opaque) ;
      pane.Set (NULL) ;
      pane.Capture (got) ;
      CHECK_CONTEXT ("%s, buffered %d: after removal the function is not called and the pane paints as before (%s)", TechnologyName (technology), buffered, CompareSame (got, plain, 0, 0, ClientWidth, ClientHeight).First ().c_str ()) ;
      CHECK_EQ (opaque.Calls.size (), (size_t) 0) ;
      CHECK_EQ (CompareSame (got, plain, 0, 0, ClientWidth, ClientHeight).Differ, 0) ;
    }
  }
}

//------------------------------------------------------------------------------------------------------------------------
// The image's alpha: 255 gives the image's colour, 0 gives the background, 128 the mix.

TEST_GROUP (BackdropBlend)
{
  for (size_t t = 0 ; t < sizeof (Technologies) / sizeof (Technologies [0]) ; t++)
  {
    const int technology = Technologies [t] ;
    for (int buffered = 1 ; buffered >= 0 ; buffered--)
    {
      Pane pane (technology, ShortText) ;
      std::vector<uint32_t> plain ;
      if (!Ready (pane, technology, plain))
        continue ;
      pane.Send (SCI_SETBUFFEREDDRAW, buffered) ;
      pane.Capture (plain) ;

      static const struct { int Alpha ; int Result ; double Tolerance ; } cases [] =
      {
        { 255, 1, 0 },                      // exactly the image
        {   0, 1, 0 },                      // exactly the background
        { 128, 1, BlendTolerance },         // the mix
        { 255, 0, 0 },                      // a zero result: exactly the background
      } ;
      for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
      {
        Backdrop b ;
        b.Alpha = cases [i].Alpha ;
        b.Result = cases [i].Result ;
        pane.Set (&b) ;
        std::vector<uint32_t> got ;
        pane.Capture (got) ;
        pane.Set (NULL) ;
        Mix m = { Image, cases [i].Result != 0 ? cases [i].Alpha : 0, Back } ;
        // every pixel that is background without the image: the whole text area but the glyphs
        Comparison c = CompareMix (got, plain, Dib (Back), 0, 0, ClientWidth, ClientHeight, m, cases [i].Tolerance) ;
        CHECK_CONTEXT ("%s, buffered %d, alpha %d, result %d: %s", TechnologyName (technology), buffered, cases [i].Alpha, cases [i].Result, c.First ().c_str ()) ;
        CHECK (c.Compared > ClientWidth * ClientHeight / 2) ;
        CHECK_EQ (c.Differ, 0) ;
        CHECK_EQ (b.NotZeroOnEntry, 0) ;
        CHECK_EQ (b.Empty, 0) ;
      }
    }
  }
}

//------------------------------------------------------------------------------------------------------------------------
// The rectangles: one per painted display line, then one below the last line when there is room, each the width of
// the text area, in window coordinates in every drawing mode; a coded image shows each window pixel its own row and
// column. Each call is given the document line its rectangle is a display line of (a line that wraps or has an
// annotation has several), and the call for the area below the last line is given -1.

struct Layout
{
  const char  *Name ;
  int         Buffered ;
  int         Phases ;
  int         Wrap ;
  int         FirstVisible ;
  bool        Margins ;
  bool        Annotation ;
  bool        Long ;
} ;

const Layout Layouts [] =
{
  { "buffered, two phases",                       1, SC_PHASES_TWO,      SC_WRAP_NONE, 0, false, false, false },
  { "unbuffered, two phases",                     0, SC_PHASES_TWO,      SC_WRAP_NONE, 0, false, false, false },
  { "buffered, multiple phases",                  1, SC_PHASES_MULTIPLE, SC_WRAP_NONE, 0, false, false, false },
  { "unbuffered, multiple phases",                0, SC_PHASES_MULTIPLE, SC_WRAP_NONE, 0, false, false, false },
  { "scrolled, buffered",                         1, SC_PHASES_TWO,      SC_WRAP_NONE, 7, false, false, true },
  { "scrolled, unbuffered, multiple phases",      0, SC_PHASES_MULTIPLE, SC_WRAP_NONE, 7, false, false, true },
  { "scrolled to near the end, unbuffered",       0, SC_PHASES_TWO,      SC_WRAP_NONE, -3, false, false, true },
  { "wrapped, buffered",                          1, SC_PHASES_TWO,      SC_WRAP_WORD, 0, false, false, false },
  { "wrapped, unbuffered, multiple phases",       0, SC_PHASES_MULTIPLE, SC_WRAP_WORD, 0, false, false, false },
  { "wrapped and scrolled, buffered",             1, SC_PHASES_TWO,      SC_WRAP_WORD, 2, false, false, false },
  { "margins, buffered",                          1, SC_PHASES_TWO,      SC_WRAP_NONE, 0, true,  false, false },
  { "margins, unbuffered, multiple phases",       0, SC_PHASES_MULTIPLE, SC_WRAP_NONE, 0, true,  false, false },
  { "annotation, buffered",                       1, SC_PHASES_TWO,      SC_WRAP_NONE, 0, false, true,  false },
  { "annotation, unbuffered",                     0, SC_PHASES_TWO,      SC_WRAP_NONE, 0, false, true,  false },
  { "annotation, unbuffered, multiple phases",    0, SC_PHASES_MULTIPLE, SC_WRAP_NONE, 0, false, true,  false },
} ;

const int LongLines = 60 ;

std::string LayoutText (const Layout& l)
{
  std::string text ;
  if (l.Long)
  {
    for (int i = 0 ; i < LongLines ; i++)
      text += i == 0 ? "ab" : "\nab" ;
    return (text) ;
  }
  if (l.Wrap != SC_WRAP_NONE)
  {
    text = "ab\n" ;
    for (int i = 0 ; i < 40 ; i++)
      text += "lorem " ;
    return (text + "\ncd\n\nef") ;
  }
  return (ShortText) ;
}

void CheckLayout (int technology, const Layout& l)
{
  const std::string text = LayoutText (l) ;
  Pane pane (technology, text.c_str ()) ;
  std::vector<uint32_t> plain ;
  if (!Ready (pane, technology, plain))
    return ;
  pane.Send (SCI_SETBUFFEREDDRAW, l.Buffered) ;
  pane.Send (SCI_SETPHASESDRAW, l.Phases) ;
  pane.Send (SCI_SETWRAPMODE, l.Wrap) ;
  if (l.Margins)
  {
    pane.Send (SCI_SETMARGINWIDTHN, 1, 20) ;
    pane.Send (SCI_SETMARGINLEFT, 0, 3) ;
    pane.Send (SCI_SETMARGINRIGHT, 0, 5) ;
  }
  if (l.Annotation)
  {
    pane.Send (SCI_ANNOTATIONSETTEXT, 1, (sptr_t) "note one\nnote two") ;
    pane.Send (SCI_ANNOTATIONSETVISIBLE, ANNOTATION_STANDARD) ;
  }
  pane.Capture (plain) ;                // lays out and wraps the lines

  // display lines of the whole document: each line's sublines and annotation lines
  const int lines = (int) pane.Send (SCI_GETLINECOUNT) ;
  int display = 0 ;
  std::vector<int> lineOf ;             // the document line of each display line
  for (int i = 0 ; i < lines ; i++)
  {
    const int count = (int) pane.Send (SCI_WRAPCOUNT, i) + (l.Annotation ? (int) pane.Send (SCI_ANNOTATIONGETLINES, i) : 0) ;
    display += count ;
    lineOf.insert (lineOf.end (), count, i) ;
  }
  const int h = pane.LineHeight () ;
  const int left = pane.TextLeft () ;
  const int right = pane.TextRight () ;
  // a negative FirstVisible counts from the end: that many lines are shown, then the area below the last line
  // (scrolling past the last line is allowed, so that the first visible line is the one asked for whatever the
  // wrapping of the technology gives)
  int first = l.FirstVisible >= 0 ? l.FirstVisible : display + l.FirstVisible ;
  pane.Send (SCI_SETENDATLASTLINE, 0) ;
  pane.Send (SCI_SETFIRSTVISIBLELINE, first) ;
  pane.Capture (plain) ;

  CHECK_CONTEXT ("%s, %s: the layout is as intended", TechnologyName (technology), l.Name) ;
  CHECK (h > 0) ;
  CHECK_EQ ((int) pane.Send (SCI_GETFIRSTVISIBLELINE), first) ;
  if (l.Wrap != SC_WRAP_NONE)
    CHECK ((int) pane.Send (SCI_WRAPCOUNT, 1) > 1) ;
  if (l.Annotation)
    CHECK_EQ ((int) pane.Send (SCI_ANNOTATIONGETLINES, 1), 2) ;
  if (l.Margins)
    CHECK_EQ (left, 23) ;

  std::vector<Sci_Rectangle> expected ;
  std::vector<int> expectedLines ;
  for (int k = 0 ; k * h < ClientHeight && first + k < display ; k++)
  {
    Sci_Rectangle r = { left, k * h, right, k * h + h } ;
    expected.push_back (r) ;
    expectedLines.push_back (lineOf [first + k]) ;
  }
  if ((display - first) * h < ClientHeight)
  {
    Sci_Rectangle r = { left, (display - first) * h, right, ClientHeight } ;
    expected.push_back (r) ;
    expectedLines.push_back (-1) ;
  }

  Backdrop b ;
  b.Kind = ImageCoded ;
  pane.Set (&b) ;
  std::vector<uint32_t> got ;
  pane.Capture (got) ;
  pane.Set (NULL) ;

  CHECK_CONTEXT ("%s, %s: one call per display line and one below the last (%d display lines from %d, height %d)", TechnologyName (technology), l.Name, display, first, h) ;
  CHECK_EQ (b.Calls.size (), expected.size ()) ;
  for (size_t i = 0 ; i < b.Calls.size () && i < expected.size () ; i++)
  {
    CHECK_CONTEXT ("%s, %s: rectangle %d of %d", TechnologyName (technology), l.Name, (int) i, (int) expected.size ()) ;
    CHECK_EQ (Text (b.Calls [i]), Text (expected [i])) ;
  }
  CHECK_CONTEXT ("%s, %s: each call is given the document line of its display line, and -1 below the last line", TechnologyName (technology), l.Name) ;
  CHECK_EQ (Text (b.Lines), Text (expectedLines)) ;
  CHECK_CONTEXT ("%s, %s: the buffer is zero on entry and no rectangle is empty", TechnologyName (technology), l.Name) ;
  CHECK_EQ (b.NotZeroOnEntry, 0) ;
  CHECK_EQ (b.Empty, 0) ;

  // the text area: every pixel that is background without the image shows its own row and column
  Comparison coded ;
  for (int y = 0 ; y < ClientHeight ; y++)
    for (int x = left ; x < right ; x++)
      if (At (plain, x, y) == Dib (Back))
        coded.Add (x, y, At (got, x, y), Coded (x, y), At (got, x, y) == Coded (x, y)) ;
  CHECK_CONTEXT ("%s, %s: the coded image lies at its window position: %s", TechnologyName (technology), l.Name, coded.First ().c_str ()) ;
  CHECK (coded.Compared > (right - left) * ClientHeight / 2) ;
  CHECK_EQ (coded.Differ, 0) ;

  // the margins are not touched
  Comparison margins = CompareSame (got, plain, 0, 0, left, ClientHeight) ;
  Comparison marginRight = CompareSame (got, plain, right, 0, ClientWidth, ClientHeight) ;
  CHECK_CONTEXT ("%s, %s: the margins are as without the image: %s, %s", TechnologyName (technology), l.Name, margins.First ().c_str (), marginRight.First ().c_str ()) ;
  CHECK_EQ (margins.Differ + marginRight.Differ, 0) ;
}

TEST_GROUP (BackdropRectangles)
{
  for (size_t i = 0 ; i < sizeof (Layouts) / sizeof (Layouts [0]) ; i++)
    CheckLayout (SC_TECHNOLOGY_DEFAULT, Layouts [i]) ;
}

TEST_GROUP (BackdropRectanglesDirectWrite)
{
  for (size_t i = 0 ; i < sizeof (Layouts) / sizeof (Layouts [0]) ; i++)
    CheckLayout (SC_TECHNOLOGY_DIRECTWRITEDC, Layouts [i]) ;
}

//------------------------------------------------------------------------------------------------------------------------
// Text stays on top of the image. The glyphs are drawn without antialiasing, so a glyph pixel is exactly Fore.

TEST_GROUP (BackdropTextOnTop)
{
  for (size_t t = 0 ; t < sizeof (Technologies) / sizeof (Technologies [0]) ; t++)
  {
    const int technology = Technologies [t] ;
    for (int buffered = 1 ; buffered >= 0 ; buffered--)
    {
      Pane pane (technology, "abcdefgh\nWMWMWMWM\n\nxyz") ;
      std::vector<uint32_t> plain ;
      if (!Ready (pane, technology, plain))
        continue ;
      pane.Send (SCI_SETBUFFEREDDRAW, buffered) ;
      pane.Capture (plain) ;
      int glyph = 0 ;
      for (size_t i = 0 ; i < plain.size () ; i++)
        glyph += plain [i] == Dib (Fore) ;
      CHECK_CONTEXT ("%s, buffered %d: the text has glyph pixels", TechnologyName (technology), buffered) ;
      CHECK (glyph > 50) ;

      // an opaque image of the background's own colour: every pixel as without it, glyphs included
      Backdrop same ;
      same.Fill = Back ;
      pane.Set (&same) ;
      std::vector<uint32_t> got ;
      pane.Capture (got) ;
      Comparison c = CompareSame (got, plain, 0, 0, ClientWidth, ClientHeight) ;
      CHECK_CONTEXT ("%s, buffered %d: an opaque image of the background colour changes nothing: %s", TechnologyName (technology), buffered, c.First ().c_str ()) ;
      CHECK_EQ (c.Differ, 0) ;

      // an opaque image of another colour: the glyph pixels are the same set, the rest is the image
      Backdrop other ;
      pane.Set (&other) ;
      pane.Capture (got) ;
      pane.Set (NULL) ;
      Comparison glyphs ;
      Comparison rest ;
      for (int y = 0 ; y < ClientHeight ; y++)
        for (int x = 0 ; x < ClientWidth ; x++)
        {
          const bool isGlyph = At (plain, x, y) == Dib (Fore) ;
          glyphs.Add (x, y, At (got, x, y) == Dib (Fore), isGlyph, (At (got, x, y) == Dib (Fore)) == isGlyph) ;
          if (!isGlyph)
            rest.Add (x, y, At (got, x, y), Dib (Image), At (got, x, y) == Dib (Image)) ;
        }
      CHECK_CONTEXT ("%s, buffered %d: the glyphs are drawn over the image: %s", TechnologyName (technology), buffered, glyphs.First ().c_str ()) ;
      CHECK_EQ (glyphs.Differ, 0) ;
      CHECK_CONTEXT ("%s, buffered %d: outside the glyphs the image: %s", TechnologyName (technology), buffered, rest.First ().c_str ()) ;
      CHECK_EQ (rest.Differ, 0) ;
    }
  }
}

//------------------------------------------------------------------------------------------------------------------------
// The layers: a base-layer selection and a base-layer caret line lie under the image, an under-text caret line over it.

TEST_GROUP (BackdropLayers)
{
  for (size_t t = 0 ; t < sizeof (Technologies) / sizeof (Technologies [0]) ; t++)
  {
    const int technology = Technologies [t] ;
    for (int buffered = 1 ; buffered >= 0 ; buffered--)
    {
      // a base-layer selection of the first line's text
      {
        Pane pane (technology, "abcdef\n\nxyz") ;
        std::vector<uint32_t> plain ;
        if (!Ready (pane, technology, plain))
          continue ;
        pane.Send (SCI_SETBUFFEREDDRAW, buffered) ;
        pane.Send (SCI_SETSELECTIONLAYER, SC_LAYER_BASE) ;
        pane.Send (SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_BACK, RefAlpha (Band, 255)) ;
        pane.Send (SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_INACTIVE_BACK, RefAlpha (Band, 255)) ;
        pane.Send (SCI_SETSEL, 0, 6) ;
        pane.Capture (plain) ;
        Backdrop b ;
        b.Alpha = 128 ;
        pane.Set (&b) ;
        std::vector<uint32_t> got ;
        pane.Capture (got) ;
        pane.Set (NULL) ;
        Mix onBand = { Image, 128, Band } ;
        Comparison c = CompareMix (got, plain, Dib (Band), 0, 0, ClientWidth, ClientHeight, onBand, BlendTolerance) ;
        CHECK_CONTEXT ("%s, buffered %d: a base-layer selection lies under the image: %s", TechnologyName (technology), buffered, c.First ().c_str ()) ;
        CHECK (c.Compared > 20) ;
        CHECK_EQ (c.Differ, 0) ;
      }

      // the caret line on the empty second line, on the base layer and then under the text
      {
        Pane pane (technology, "ab\n\ncd") ;
        std::vector<uint32_t> plain ;
        if (!Ready (pane, technology, plain))
          continue ;
        pane.Send (SCI_SETBUFFEREDDRAW, buffered) ;
        pane.Send (SCI_GOTOLINE, 1) ;
        pane.Send (SCI_SETCARETLINEVISIBLEALWAYS, 1) ;
        pane.Send (SCI_SETCARETLINELAYER, SC_LAYER_BASE) ;
        pane.Send (SCI_SETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK, RefAlpha (Band, 255)) ;
        const int h = pane.LineHeight () ;
        pane.Capture (plain) ;
        Mix band = { Band, 255, Band } ;
        Comparison shown = CompareMix (plain, plain, Dib (Band), 0, h, ClientWidth, 2 * h, band, 0) ;
        CHECK_CONTEXT ("%s, buffered %d: the base-layer caret line fills the second line", TechnologyName (technology), buffered) ;
        CHECK_EQ (shown.Compared, ClientWidth * h) ;

        Backdrop b ;
        b.Alpha = 128 ;
        pane.Set (&b) ;
        std::vector<uint32_t> got ;
        pane.Capture (got) ;
        pane.Set (NULL) ;
        Mix onBand = { Image, 128, Band } ;
        Comparison c = CompareMix (got, plain, Dib (Band), 0, h, ClientWidth, 2 * h, onBand, BlendTolerance) ;
        CHECK_CONTEXT ("%s, buffered %d: a base-layer caret line lies under the image: %s", TechnologyName (technology), buffered, c.First ().c_str ()) ;
        CHECK_EQ (c.Compared, ClientWidth * h) ;
        CHECK_EQ (c.Differ, 0) ;

        pane.Send (SCI_SETCARETLINELAYER, SC_LAYER_UNDER_TEXT) ;
        pane.Send (SCI_SETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK, RefAlpha (Band, 128)) ;
        Backdrop opaque ;
        pane.Set (&opaque) ;
        pane.Capture (got) ;
        pane.Set (NULL) ;
        Mix overImage = { Band, 128, Image } ;
        c = CompareMix (got, plain, Dib (Band), 0, h, ClientWidth, 2 * h, overImage, BlendTolerance) ;
        CHECK_CONTEXT ("%s, buffered %d: a translucent under-text caret line lies over the image: %s", TechnologyName (technology), buffered, c.First ().c_str ()) ;
        CHECK_EQ (c.Compared, ClientWidth * h) ;
        CHECK_EQ (c.Differ, 0) ;
      }
    }
  }
}

//------------------------------------------------------------------------------------------------------------------------
// Where the function is not called: phases draw one, printing, after removal.

TEST_GROUP (BackdropNotCalled)
{
  for (size_t t = 0 ; t < sizeof (Technologies) / sizeof (Technologies [0]) ; t++)
  {
    const int technology = Technologies [t] ;
    for (int buffered = 1 ; buffered >= 0 ; buffered--)
    {
      Pane pane (technology, ShortText) ;
      std::vector<uint32_t> plain ;
      if (!Ready (pane, technology, plain))
        continue ;
      pane.Send (SCI_SETBUFFEREDDRAW, buffered) ;
      pane.Send (SCI_SETPHASESDRAW, SC_PHASES_ONE) ;
      pane.Capture (plain) ;
      Backdrop b ;
      pane.Set (&b) ;
      std::vector<uint32_t> got ;
      pane.Capture (got) ;
      Comparison c = CompareSame (got, plain, 0, 0, ClientWidth, ClientHeight) ;
      CHECK_CONTEXT ("%s, buffered %d: phases draw one: not called, nothing drawn: %s", TechnologyName (technology), buffered, c.First ().c_str ()) ;
      CHECK_EQ (b.Calls.size (), (size_t) 0) ;
      CHECK_EQ (c.Differ, 0) ;

      pane.Send (SCI_SETPHASESDRAW, SC_PHASES_TWO) ;
      b.Calls.clear () ;
      pane.Capture (got) ;
      CHECK_CONTEXT ("%s, buffered %d: called again with phases draw two", TechnologyName (technology), buffered) ;
      CHECK (b.Calls.size () > 0) ;

      // printing into a memory DC with the function set
      b.Calls.clear () ;
      HDC screen = GetDC (NULL) ;
      HDC dc = CreateCompatibleDC (screen) ;
      HBITMAP bitmap = CreateCompatibleBitmap (screen, 400, 400) ;
      ReleaseDC (NULL, screen) ;
      HGDIOBJ old = SelectObject (dc, bitmap) ;
      Sci_RangeToFormat fr = {} ;
      fr.hdc = dc ;
      fr.hdcTarget = dc ;
      fr.rc.left = 0 ;
      fr.rc.top = 0 ;
      fr.rc.right = 400 ;
      fr.rc.bottom = 400 ;
      fr.rcPage = fr.rc ;
      fr.chrg.cpMin = 0 ;
      fr.chrg.cpMax = (Sci_PositionCR) pane.Send (SCI_GETLENGTH) ;
      const sptr_t printed = pane.Send (SCI_FORMATRANGE, 1, (sptr_t) &fr) ;
      pane.Send (SCI_FORMATRANGE, 0, 0) ;
      SelectObject (dc, old) ;
      DeleteObject (bitmap) ;
      DeleteDC (dc) ;
      CHECK_CONTEXT ("%s, buffered %d: SCI_FORMATRANGE prints the document without calling the function", TechnologyName (technology), buffered) ;
      CHECK_EQ (printed, pane.Send (SCI_GETLENGTH)) ;
      CHECK_EQ (b.Calls.size (), (size_t) 0) ;

      pane.Set (NULL) ;
      b.Calls.clear () ;
      pane.Capture (got) ;
      CHECK_CONTEXT ("%s, buffered %d: not called after removal", TechnologyName (technology), buffered) ;
      CHECK_EQ (b.Calls.size (), (size_t) 0) ;
    }
  }
}

//------------------------------------------------------------------------------------------------------------------------
// A result above 10 is a contrast in tenths: the text over the image has it, as far as it has it on its own background.

// the relative luminance of a colour and the contrast ratio of two, as WCAG has them
double Luminance (Colour c)
{
  const int channels [3] = { c.r, c.g, c.b } ;
  double linear [3] ;
  for (int i = 0 ; i < 3 ; i++)
    linear [i] = channels [i] <= 10 ? channels [i] / 255.0 / 12.92 : std::pow ((channels [i] / 255.0 + 0.055) / 1.055, 2.4) ;
  return (0.2126 * linear [0] + 0.7152 * linear [1] + 0.0722 * linear [2]) ;
}

double Contrast (Colour a, Colour b)
{
  const double la = Luminance (a) ;
  const double lb = Luminance (b) ;
  return (((la > lb ? la : lb) + 0.05) / ((la > lb ? lb : la) + 0.05)) ;
}

Colour Mixed (Colour top, int alpha, Colour bottom)
{
  Colour c = { (int) (Over (top.r, alpha, bottom.r) + 0.5), (int) (Over (top.g, alpha, bottom.g) + 0.5), (int) (Over (top.b, alpha, bottom.b) + 0.5) } ;
  return (c) ;
}

// The colours in which a pane draws its text (without antialiasing: a letter's pixels are of one colour). The text's pixels are those
// that have the text's colour without a backdrop.
class TextColours
{
public:
  TextColours (int technology, const char *text, Colour fore, Colour back) : pane (technology, text), Usable (false), Text (fore)
  {
    std::vector<uint32_t> first ;
    if (!Ready (pane, technology, first))
      return ;
    pane.Send (SCI_STYLESETFORE, STYLE_DEFAULT, Ref (fore)) ;
    pane.Send (SCI_STYLESETBACK, STYLE_DEFAULT, Ref (back)) ;
    pane.Send (SCI_STYLECLEARALL) ;
    Usable = pane.Capture (plain) && Count (plain, Dib (fore), 0, ClientWidth) > 20 ;
    CHECK (Usable) ;
  }

  // the colours of the text's pixels between two columns, with the backdrop b, each once
  std::vector<uint32_t> With (Backdrop& b, int left = 0, int right = ClientWidth)
  {
    std::vector<uint32_t> got ;
    std::vector<uint32_t> found ;
    pane.Set (&b) ;
    pane.Capture (got) ;
    for (int y = 0 ; y < ClientHeight ; y++)
      for (int x = left ; x < right ; x++)
        if (At (plain, x, y) == Dib (Text))
        {
          bool known = false ;
          for (size_t i = 0 ; i < found.size () && !known ; i++)
            known = found [i] == At (got, x, y) ;
          if (!known)
            found.push_back (At (got, x, y)) ;
        }
    return (found) ;
  }

  Pane      pane ;
  bool      Usable ;

private:
  Colour                Text ;
  std::vector<uint32_t> plain ;

  static int Count (const std::vector<uint32_t>& pixels, uint32_t colour, int left, int right)
  {
    int n = 0 ;
    for (int y = 0 ; y < ClientHeight ; y++)
      for (int x = left ; x < right ; x++)
        n += At (pixels, x, y) == colour ? 1 : 0 ;
    return (n) ;
  }
} ;

Colour Of (uint32_t dib)
{
  Colour c = { Channel (dib, 16), Channel (dib, 8), Channel (dib, 0) } ;
  return (c) ;
}

const Colour White  = { 255, 255, 255 } ;
const Colour Black  = {   0,   0,   0 } ;
const Colour Green  = {   0, 128,   0 } ;
const Colour Purple = { 128,   0, 128 } ;
const Colour Pale   = { 200, 200, 200 } ;
const Colour Night  = {  20,  20,  20 } ;
const Colour Blue   = {  90,  90, 255 } ;

TEST_GROUP (BackdropContrast)
{
  // the text, its background, the image over it, its alpha, the contrast asked for in tenths; whether the text's colour changes
  static const struct { const char *What ; Colour Text ; Colour Back ; Colour Image ; int Alpha ; int Result ; bool Changes ; } cases [] =
  {
    { "green on white over black at half",            Green,  White, Black, 128, 30, true  },
    { "purple on white over black at half",           Purple, White, Black, 128, 30, true  },
    { "green on white over black, a lower contrast",  Green,  White, Black, 128, 20, true  },
    { "black on white over black: enough as it is",   Black,  White, Black, 128, 30, false },
    { "green on white over white",                    Green,  White, White, 128, 30, false },
    { "green on white over nothing",                  Green,  White, Black,   0, 30, false },
    { "green on white over black, no contrast asked", Green,  White, Black, 128,  1, false },
    { "green on white over black, a contrast of 1",   Green,  White, Black, 128, 10, false },
    { "blue on near black over white at half",        Blue,   Night, White, 128, 30, true  },
    { "blue on near black over black",                Blue,   Night, Black, 128, 30, false },
    { "a pale grey on white over nothing",            Pale,   White, Black,   0, 30, false },
    { "a pale grey on white over black at a quarter", Pale,   White, Black,  64, 30, true  }
  } ;

  for (size_t t = 0 ; t < sizeof (Technologies) / sizeof (Technologies [0]) ; t++)
    for (const auto& c : cases)
    {
      TextColours text (Technologies [t], "WWWW MMMM\n\nHHHH", c.Text, c.Back) ;
      if (!text.Usable)
        continue ;
      Backdrop b ;
      b.Fill = c.Image ;
      b.Alpha = c.Alpha ;
      b.Result = c.Result ;
      const std::vector<uint32_t> found = text.With (b) ;
      CHECK_CONTEXT ("%s: %s: %d colours, the first 0x%06X", TechnologyName (Technologies [t]), c.What, (int) found.size (), found.empty () ? 0 : (unsigned) found [0]) ;
      if (!CHECK_EQ (found.size (), (size_t) 1))
        continue ;
      const Colour now = Of (found [0]) ;
      const Colour behind = Mixed (c.Image, c.Alpha, c.Back) ;
      CHECK_EQ (found [0] != Dib (c.Text), c.Changes) ;
      if (!c.Changes)
        continue ;
      // it has the contrast asked for, or that which it has on its own background if this is less; and no more than that is changed
      const double wanted = std::fmin (c.Result / 10.0, Contrast (c.Text, c.Back)) ;
      CHECK (Contrast (now, behind) > wanted - 0.05) ;
      CHECK (Contrast (now, behind) < wanted + 0.25) ;
      // further away from its background, in the direction in which it stood off
      CHECK ((Luminance (now) < Luminance (c.Text)) == (Luminance (c.Text) < Luminance (c.Back))) ;
      // green stays green
      const int strongest = c.Text.g > c.Text.b ? now.g : now.b ;
      CHECK (strongest >= now.r && strongest >= now.g && strongest >= now.b) ;
    }
}

TEST_GROUP (BackdropContrastOnlyWhereNeeded)
{
  for (size_t t = 0 ; t < sizeof (Technologies) / sizeof (Technologies [0]) ; t++)
  {
    // two words of one colour in two styles, at the two ends of a line; the image is dark in the right half only
    Pane probe (Technologies [t], "") ;
    const int letters = ClientWidth / (int) probe.Send (SCI_TEXTWIDTH, STYLE_DEFAULT, (sptr_t) "W") ;
    if (!CHECK (letters >= 10))
      continue ;
    TextColours text (Technologies [t], ("WW" + std::string ((size_t) letters - 4, ' ') + "MM").c_str (), Green, White) ;
    if (!text.Usable)
      continue ;
    text.pane.Send (SCI_STARTSTYLING, 0) ;
    text.pane.Send (SCI_SETSTYLING, 3, 1) ;
    text.pane.Send (SCI_SETSTYLING, letters - 3, 2) ;
    Backdrop b ;
    b.Kind = ImageHalf ;
    b.Fill = Black ;
    b.Alpha = 128 ;
    b.Result = 30 ;
    const std::vector<uint32_t> left = text.With (b, 0, ClientWidth / 2) ;
    const std::vector<uint32_t> right = text.With (b, ClientWidth / 2, ClientWidth) ;
    CHECK_CONTEXT ("%s: %d and %d colours", TechnologyName (Technologies [t]), (int) left.size (), (int) right.size ()) ;
    if (CHECK_EQ (left.size (), (size_t) 1))
      CHECK_EQ (left [0], Dib (Green)) ;
    if (CHECK_EQ (right.size (), (size_t) 1))
      CHECK (Contrast (Of (right [0]), Mixed (Black, 128, White)) > 2.95) ;

    // one word across the middle keeps one colour, which can be read over the dark half
    text.pane.Send (SCI_STARTSTYLING, 0) ;
    text.pane.Send (SCI_SETSTYLING, letters, 1) ;
    const std::vector<uint32_t> all = text.With (b) ;
    CHECK_CONTEXT ("%s: %d colours in one word", TechnologyName (Technologies [t]), (int) all.size ()) ;
    if (CHECK_EQ (all.size (), (size_t) 1))
      CHECK (Contrast (Of (all [0]), Mixed (Black, 128, White)) > 2.95) ;
  }
}

// Not tested here: that setting or removing the function, and scrolling while it is set, invalidate the text area.
// A window that is never shown has an empty visible region, so Windows keeps no update region for it and
// GetUpdateRect has nothing to report.

} // namespace
